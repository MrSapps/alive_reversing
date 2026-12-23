#include "../Bot/Actions/ActionTask.hpp"
#include "../Bot/Actions/Mudokons/Table.hpp"
#include "BotTestsShared.hpp"
#include "../Bot/ZWindow.hpp"
#include "../Bot/ZCrossing.hpp"
#include "../../AliveLibAE/InvisibleEffect.hpp"
#include "../Bot/Facts/Throws.hpp"
#include "../Grid.hpp"
#include "ThrowsGameData.hpp"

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

TEST(BotAoSaves, AOneWayStepThatLedToNoPlanIsBannedAfterTheRewindToThePathsStart)
{
    EXPECT_TRUE(OneWayBanned(false, true, StuckWhy::eNoPlan, 3));
    EXPECT_TRUE(OneWayBanned(false, true, StuckWhy::eNoPlan, 7));
    // not before the path's first save is where the rewind goes, nor for another kind of stuck
    EXPECT_FALSE(OneWayBanned(false, true, StuckWhy::eNoPlan, 2));
    EXPECT_FALSE(OneWayBanned(false, true, StuckWhy::eOther, 3));
}

TEST(BotAoSaves, NoOneWayStepIsBannedInAeNorWithoutSavingThem)
{
    EXPECT_FALSE(OneWayBanned(true, true, StuckWhy::eNoPlan, 3));
    EXPECT_FALSE(OneWayBanned(false, false, StuckWhy::eNoPlan, 3));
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
    // down from an earlier one as it is said, and up again before their duck for this one: not fired on the old duck
    // (the Stock Yards' path 2: #8011 down at 781 as it was said, up at 739 nine frames on, shot)
    LookOutRun(true, true, &spoke, &standing, &ducked, &late, true);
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

// AO, saving them: off a bird portal's screen and back by a hoist up that takes him over the screens' edge, let go of as the screen
// changes (RescueTask::HangTripFoot). RuptureFarms' return path 16: the portal of 3636,1276 lost its doves to the Slig asleep by it,
// and the only way off its screen was up from 1174 to the floor of 795, where the Slig of 3462 shot him as he came up.
// Hung under two ledges: the pull-up and the climb after it are timed as one from the frame after the press, to the mine's own box and the
// measured poses: there are mine placements where that is clear and where it is not, nothing is clear that a frame's box meets, and the same
// lap is refused when its box is 2 px nearer. The Scrabanian Temple's path 6, 390,317 up to 390,213 past the mine whose box clears his by 1 pixel.
TEST(BotGoTo, AChainOfTwoHoistsIsTimedAsOneFromThePress)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
    in.mLines.push_back(Line(3142, 795, 3571, 795, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1174, 3577, 1270));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3546, 795, 3572, 1170));
    NavGraph g;
    g.Build(in);
    const s32 foot = g.NodeAt(3562, 1174, false);
    const s32 top = g.NodeAt(3562, 795, false);
    ASSERT_GE(foot, 0);
    ASSERT_GE(top, 0);
    const NavEdge* up = FindEdge(g, foot, top, EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    const s32 edge = static_cast<s32>(up - g.Edges().data());
    std::vector<bool> clear;
    for (s32 d = 0; d <= 200; d++)
    {
        TestMine mine;
        mine.mXs = {3440 + d, 3500 + d, 3500 + d, 3440 + d, 3440 + d};
        mine.mYs = {1160, 1160, 1168, 1168, 1160};
        mine.mPace = 3.5;
        u32 frame = 0;
        const BombCycle cycle = Watched(mine, frame);
        clear.push_back(GoToTask::ChainGap(g, cycle, foot, edge, true, 1) >= 0);
    }
    bool any = false;
    bool none = false;
    for (const bool c : clear)
    {
        any = any || c;
        none = none || !c;
    }
    EXPECT_TRUE(any);
    EXPECT_TRUE(none);
}

// The way down is timed as one move too: the climb down, the landing, the walk off the floor's end and the fall, from the press, to the mine's box and the
// measured poses. The Scrabanian Temple's path 6, 390,213 down to 390,317 and off its end past the mine that passes the floor.
TEST(BotGoTo, TheWayDownAndOffAFloorsEndIsTimedAsOneFromThePress)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
    in.mLines.push_back(Line(3142, 795, 3571, 795, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1174, 3577, 1270));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3546, 795, 3572, 1170));
    NavGraph g;
    g.Build(in);
    const s32 foot = g.NodeAt(3562, 1174, false);
    const s32 top = g.NodeAt(3562, 795, false);
    ASSERT_GE(foot, 0);
    ASSERT_GE(top, 0);
    // (the rows are about the two nodes of the edge given: the first is the ledge, the second the floor; here the graph's hoist-up edge from the
    // foot to the top serves as the two nodes, the floor being the top)
    const NavEdge* up = FindEdge(g, foot, top, EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    const s32 edge = static_cast<s32>(up - g.Edges().data());
    bool clear = false;
    bool hit = false;
    for (s32 yy = 760; yy <= 820; yy += 20)
    {
        for (s32 d = 0; d <= 200; d += 2)
        {
            TestMine mine;
            mine.mXs = {3440 + d, 3500 + d, 3500 + d, 3440 + d, 3440 + d};
            mine.mYs = {yy, yy, yy + 8, yy + 8, yy};
            mine.mPace = 3.5;
            u32 frame = 0;
            const BombCycle cycle = Watched(mine, frame);
            const s32 gap = GoToTask::DescentGap(g, cycle, foot, edge, true, 1);
            clear = clear || gap >= 0;
            hit = hit || gap < 0;
        }
    }
    EXPECT_TRUE(clear);
    EXPECT_TRUE(hit);
}

TEST(BotAoSaves, OffAPortalsScreenAndBackIsByAHoistUpOverTheScreensEdge)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3176, 1276, 3904, 1276, 0));
    in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
    in.mLines.push_back(Line(3142, 795, 3571, 795, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1174, 3577, 1270));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3546, 795, 3572, 1170));
    NavGraph g;
    g.Build(in);
    const s32 below = g.NodeAt(3462, 1276, false);
    const s32 foot = g.NodeAt(3562, 1174, false);
    const s32 top = g.NodeAt(3562, 795, false);
    ASSERT_GE(below, 0);
    ASSERT_GE(foot, 0);
    ASSERT_GE(top, 0);
    ASSERT_NE(FindEdge(g, foot, top, EdgeKind::eHoistUp), nullptr);
    const s32 cam = g.CameraOf(3636, 1271);
    const NavGraph::EdgeCost cost = [](const NavEdge& e) { return e.mCost; };
    EXPECT_EQ(RescueTask::HangTripFoot(g, below, cam, cost), foot);
    EXPECT_EQ(RescueTask::HangTripFoot(g, foot, cam, cost), foot);
    // from off the screen: none
    EXPECT_EQ(RescueTask::HangTripFoot(g, top, cam, cost), -1);
    // a floor that runs on off the screen nearer than the hoist: that way, as before
    NavInput side = in;
    side.mLines[0] = Line(3176, 1276, 4200, 1276, 0);
    NavGraph gw;
    gw.Build(side);
    EXPECT_EQ(RescueTask::HangTripFoot(gw, gw.NodeAt(4062, 1276, false), gw.CameraOf(3636, 1271), cost), -1);
    EXPECT_EQ(RescueTask::HangTripFoot(gw, gw.NodeAt(3462, 1276, false), gw.CameraOf(3636, 1271), cost), gw.NodeAt(3562, 1174, false));
    // the floor up there on the same screen: no hoist off it
    NavInput same = in;
    same.mLines[2] = Line(3142, 1000, 3571, 1000, 0);
    same.mFeatures[1] = Feature(FeatureKind::eHoist, 3546, 1000, 3572, 1170);
    NavGraph gs;
    gs.Build(same);
    EXPECT_EQ(RescueTask::HangTripFoot(gs, gs.NodeAt(3462, 1276, false), gs.CameraOf(3636, 1271), cost), -1);
    // AE: as it was
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_EQ(RescueTask::HangTripFoot(ga, ga.NodeAt(3462, 1276, false), ga.CameraOf(3636, 1271), cost), -1);
}

// AO: a bird portal of Abe's whose doves an awake Slig on its floor walks within reach of (BirdPortal::IsScaredAway) opens for no
// chant while it is there: the way through it wants that Slig dead (Domain::PortalScarers). RuptureFarms' return path 16: the portal
// of 3353,795 by the beat of Slig#9010, the only way out from under the floor of 795.
TEST(BotAoSaves, AnAbePortalWhoseDovesASligWalksBy)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3142, 795, 3571, 795, 0));
    in.mLines.push_back(Line(3523, 695, 3797, 695, 0));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 3353, 774, 3377, 798));
    NavGraph g;
    g.Build(in);
    NavEdge e;
    e.mKind = EdgeKind::ePortal;
    e.mFeature = 0;
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 9010, 3451, 773, 3475, 797);
    world.mEntities.push_back(slig);
    // awake, walking its screen: it comes by
    EXPECT_EQ(Domain::PortalScarers(g, world, e), std::vector<u32>{9010});
    // asleep: not
    world.mEntities[0].mState = 1;
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0].mState = 0;
    // one that stands and listens 98 off: not
    world.mEntities[0].mInputs[6] = 1;
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0].mInputs[6] = 0;
    // a beat that comes within 75: it does; one that stops 87 short: not
    world.mEntities[0].mBeatMin = 3420;
    world.mEntities[0].mBeatMax = 3600;
    EXPECT_EQ(Domain::PortalScarers(g, world, e).size(), 1u);
    world.mEntities[0].mBeatMin = 3440;
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0].mBeatMin = 0;
    world.mEntities[0].mBeatMax = 0;
    // dead: not
    world.mEntities[0].mGone = true;
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0].mGone = false;
    // on the floor over it: not
    world.mEntities[0] = MakeEntity(EntityKind::eSlig, 9018, 3627, 672, 3651, 696);
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0] = slig;
    // not a portal edge, or AE: nothing
    NavEdge walk = e;
    walk.mKind = EdgeKind::eWalk;
    EXPECT_TRUE(Domain::PortalScarers(g, world, walk).empty());
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_TRUE(Domain::PortalScarers(ga, world, e).empty());
}

TEST(BotAoSaves, StuckWithNoPlanGivesUpTheMudokonsNotYetSavedAndGoesBackToThePathsFirstSave)
{
    EXPECT_EQ(::Bot::Bot::StuckBackAt(false, true, StuckWhy::eNoPlan), 1);
    EXPECT_EQ(::Bot::Bot::StuckBackAt(false, true, StuckWhy::eOther), 3);
    EXPECT_EQ(::Bot::Bot::StuckBackAt(true, true, StuckWhy::eNoPlan), 3);
    EXPECT_EQ(::Bot::Bot::StuckBackAt(false, false, StuckWhy::eNoPlan), 3);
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
        const std::string log = BotTestAccess::CantBeHadDiag(bot, "Save Mudokon#4002", GoalId{GoalKind::eSaveMud, 4002});
        EXPECT_NE(log.find("(diag) no usable action rescues Mudokon#4002"), std::string::npos) << log;
        EXPECT_EQ(log.find("(diag)"), log.rfind("(diag)")) << log;
    }
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, false, 300, 100);
        EXPECT_EQ(BotTestAccess::CantBeHadDiag(bot, "Save Mudokon#4002", GoalId{GoalKind::eSaveMud, 4002}).find("(diag)"), std::string::npos);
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

// AO save_all: a rescue down a drop whose way back up needs a Slig dead is planned with the kill first, as a goal of its own
TEST(BotAoSaves, ARescueWhoseWayOutNeedsAKillIsPlannedWithTheKillFirst)
{
    const u32 kMud = 100;
    const u32 kSligDead = 101;
    // Region 1 is up, 2 is down; the way up needs the Slig dead, and the kill can only be done from up
    const std::vector<Goap::Action> actions = {
        Act("down", {{Key::kRegion, 1}}, {{Key::kRegion, 2}}, 1),
        Act("kill the Slig", {{Key::kRegion, 1}}, {{kSligDead, 1}}, 30),
        Act("up", {{Key::kRegion, 2}, {kSligDead, 1}}, {{Key::kRegion, 1}}, 1),
        Act("rescue", {{Key::kRegion, 2}}, {{kMud, 1}}, 5),
        Act("exit", {{Key::kRegion, 1}}, {{Key::kExited, 1}}, 1),
    };
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const Goap::Plan plain = Goap::Planner::Find(start, {{kMud, 1}}, actions);
    ASSERT_TRUE(plain.mFound);
    EXPECT_FALSE(Goap::Planner::Find(Goap::Planner::Apply(start, plain, actions), {{Key::kExited, 1}}, actions).mFound);
    const Goap::Plan staged = BotTestAccess::PlanLackedFirst(start, {{kMud, 1}}, plain, actions);
    ASSERT_TRUE(staged.mFound);
    ASSERT_EQ(staged.mSteps.size(), 3u);
    EXPECT_EQ(actions[static_cast<std::size_t>(staged.mSteps[0])].mName, "kill the Slig");
    EXPECT_TRUE(Goap::Planner::Apply(start, staged, actions).HasAll({{kMud, 1}, {kSligDead, 1}}));
    EXPECT_TRUE(Goap::Planner::Find(Goap::Planner::Apply(start, staged, actions), {{Key::kExited, 1}}, actions).mFound);
    // The kill can't be had at all: no plan in stages
    std::vector<Goap::Action> nokill = actions;
    nokill.erase(nokill.begin() + 1);
    const Goap::Plan plain2 = Goap::Planner::Find(start, {{kMud, 1}}, nokill);
    ASSERT_TRUE(plain2.mFound);
    EXPECT_FALSE(BotTestAccess::PlanLackedFirst(start, {{kMud, 1}}, plain2, nokill).mFound);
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

// AO: the frames stood and turned before a stretch's first move are noisy too when that move is (the Stock Yards' path 2, the running jump
// from 2388: the noise starts a few frames after the go, and the Slig six frames short of leaving the screen heard it and came back)
TEST(BotBeatWay, NoiseCountsFromAStretchsFirstFrame)
{
    NavGraph g;
    g.Build(AoSligPit());
    s32 jump = -1;
    s32 walk = -1;
    for (std::size_t k = 0; k < g.Edges().size(); k++)
    {
        const NavEdge& e = g.Edges()[k];
        if (jump < 0 && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump))
        {
            jump = static_cast<s32>(k);
        }
        if (walk < 0 && e.mKind == EdgeKind::eWalk)
        {
            walk = static_cast<s32>(k);
        }
    }
    ASSERT_GE(jump, 0);
    ASSERT_GE(walk, 0);
    const std::vector<BeatWayTask::Pose> hop = BeatWayTask::LegPoses(g, {jump}, 1, g.Edges()[jump].mLeft);
    ASSERT_FALSE(hop.empty());
    EXPECT_TRUE(hop.front().mNoisy);
    // (a plain walk, silent: as before)
    const std::vector<BeatWayTask::Pose> plain = BeatWayTask::LegPoses(g, {walk}, 1, g.Edges()[walk].mLeft);
    ASSERT_FALSE(plain.empty());
    EXPECT_FALSE(plain.front().mNoisy);
}
// AO save_all: in over a screen's edge in front of an awake Slig of the map placed facing that edge: only with it dead
TEST(BotAoSaves, InOverAScreensEdgeInFrontOfASligPlacedFacingItIsOnlyWithItDead)
{
    // The walks in from the right screen onto the left one: plain (no Slig dead in its needs) and with the Slig dead
    const auto ways = [](bool saves, bool facesEdge, s32& plain, s32& dead, bool chases = false)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = saves;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 213, 1639, 213, 0));
        NavGraph g;
        g.Build(in);
        World world;
        Entity slig = MakeEntity(EntityKind::eSlig, 7000, 437, 173, 462, 213);
        slig.mOp = facesEdge ? 0 : 1;
        slig.mInputs[1] = chases ? 1 : 0;
        world.mEntities.push_back(slig);
        const s32 abe = g.NodeAt(1500, 213, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
        plain = 0;
        dead = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Cross walk 1") != 0)
            {
                continue;
            }
            const bool needsDead = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(7000), 2}) != a.mPre.end();
            (needsDead ? dead : plain)++;
        }
    };
    s32 plain = 0;
    s32 dead = 0;
    ways(true, true, plain, dead);
    EXPECT_EQ(plain, 0);
    EXPECT_GT(dead, 0);
    // (with its back to that edge: no Slig to mind, one region)
    ways(true, false, plain, dead);
    EXPECT_EQ(dead, 0);
    // (not saving them: as it was, dearly)
    ways(false, true, plain, dead);
    EXPECT_GT(plain, 0);
    // (one that comes after him once it has seen him: that walk in is what lures it, Paramonian Temple's path 1, Slig#3001)
    ways(true, true, plain, dead, true);
    EXPECT_GT(plain, 0);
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
    EXPECT_TRUE(BotTestAccess::MovingBombsFirstFor(false, "Save Mudokon#2010", GoalId{GoalKind::eSaveMud, 2010}));
    EXPECT_TRUE(BotTestAccess::MovingBombsFirstFor(false, "Set switch 138 for a door of another path", GoalId{GoalKind::eSetSwitch, 138}));
    EXPECT_FALSE(BotTestAccess::MovingBombsFirstFor(false, "Leave the path", GoalId{GoalKind::eLeavePath, 0}));
    EXPECT_FALSE(BotTestAccess::MovingBombsFirstFor(true, "Save Mudokon#2010", GoalId{GoalKind::eSaveMud, 2010}));
}

// K8: put back to a save with a blank memory, the paths he has been in are still known as been in (AO as AE)
// RuptureFarms' path 16, seeds 3 and 4: the way out planned after a missed grenade left the rescues no plan was kept on from the
// save before the throw, and three Mudokons were left behind
TEST(BotAoSaves, AWayOutPlannedAfterTheSaveWithRescuesUnplannedIsThoughtOutAgainThere)
{
    EXPECT_TRUE(BotTestAccess::KeptWayOutStale(false, true, true, 4456, 4166));
    // made before the save: it held there too
    EXPECT_FALSE(BotTestAccess::KeptWayOutStale(false, true, true, 4100, 4166));
    // no rescue was left unplanned for it
    EXPECT_FALSE(BotTestAccess::KeptWayOutStale(false, true, false, 4456, 4166));
    EXPECT_FALSE(BotTestAccess::KeptWayOutStale(true, true, true, 4456, 4166));
    EXPECT_FALSE(BotTestAccess::KeptWayOutStale(false, false, true, 4456, 4166));
}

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
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000 and through at once", "no route from 9806,313 (refused: ...)", FailWhy::eNoRoute), "#6000");
    // Another failure of it, and another task, are not a miss
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000 and through at once", "a Slig watches", FailWhy::eOther), "");
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000", "no route from 9806,313", FailWhy::eNoRoute), "");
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
    EXPECT_EQ(BotTestAccess::GoalToHold("Save Mudokon#18001", GoalId{GoalKind::eSaveMud, 18001}, "Stock up on grenades before leaving", GoalId{GoalKind::eStockUp, 0}), "Save Mudokon#18001");
    EXPECT_EQ(BotTestAccess::GoalToHold("Leave the path", GoalId{GoalKind::eLeavePath, 0}, "Save Mudokon#18001", GoalId{GoalKind::eSaveMud, 18001}), "Save Mudokon#18001");
    EXPECT_EQ(BotTestAccess::GoalToHold("Save Mudokon#1", GoalId{GoalKind::eSaveMud, 1}, "Save Mudokon#2", GoalId{GoalKind::eSaveMud, 2}), "Save Mudokon#1");
    EXPECT_EQ(BotTestAccess::GoalToHold("Leave the path", GoalId{GoalKind::eLeavePath, 0}, "Stock up on grenades before leaving", GoalId{GoalKind::eStockUp, 0}), "");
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
    EXPECT_TRUE(Domain::LureCellOk(g, world, node));
    SligAt shooter;
    shooter.mX = 500;
    shooter.mY = 250;
    shooter.mZShoot = true;
    shooter.mHalf = true;
    world.mSligs.push_back(shooter);
    EXPECT_FALSE(Domain::LureCellOk(g, world, node));
    // every profile: a spot a background Slig shoots him on is no stand
    EXPECT_FALSE(Domain::LureCellOk(g, world, node));
    // One asleep shoots nobody
    world.mSligs[0].mAsleep = true;
    EXPECT_TRUE(Domain::LureCellOk(g, world, node));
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

// The Rupture Farms return's path 7: #3006 at 2338,315 facing left, the hello cell two off it on that side was 2288, 240 into its
// screen, in the gap past the edge: come onto the screen he was past it, and sent back to it he went over the edge, to and fro. A
// hello cell is never one he can't stop in; the other side, on the screen, is.
TEST(BotAoSaves, TheHelloCellIsNeverInTheGapPastTheScreensEdge)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1024 + 230, 200, 1024 + 450, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(AoTalkMud(5002, 1024 + 290));
    world.mEntities[0].mLiveY = 200;
    const s32 mudNode = g.NodeAt(1024 + 290, 200, false);
    ASSERT_GE(mudNode, 0);
    const s32 gap = g.NodeAt(1024 + 240, 200, false, 3);
    ASSERT_GE(gap, 0);
    EXPECT_TRUE(::Bot::RecruitTask::AoPastScreenEdge(g.Nodes()[gap]));
    EXPECT_FALSE(::Bot::RecruitTask::AoPastScreenEdge(g.Nodes()[mudNode]));
    // the near cell to its left is 240 into the screen: none on that side
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 1024 + 290, 200, 0, -1, 4), 0);
    // the right side, in view
    const s32 n = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 1024 + 290, 200, 0, 1, 4);
    ASSERT_GE(n, 0);
    EXPECT_FALSE(::Bot::RecruitTask::AoPastScreenEdge(g.Nodes()[n]));
    // a screen's last cells in view: 615 is, 640 isn't (and a camera to the left of 0 too)
    NavNode at;
    at.mX = 2048 + 615;
    EXPECT_FALSE(::Bot::RecruitTask::AoPastScreenEdge(at));
    at.mX = 2048 + 640;
    EXPECT_TRUE(::Bot::RecruitTask::AoPastScreenEdge(at));
    at.mX = -1024 + 300;
    EXPECT_FALSE(::Bot::RecruitTask::AoPastScreenEdge(at));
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
    // one gone (its doves are brought back by the trip off its screen and back, which the word would undo) is as near; one of the other
    // scale is nothing to it
    world.mEntities[1].mGone = true;
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), 0);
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

TEST(BotAoSaves, AFollowerIsCalledDownFromACellHeWalksToFromWhereItLands)
{
    // the ledge of 450..610 over the floor of 250..610, walled at 380 between the cells it is called from
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(450, 214, 610, 214, 0));
    in.mLines.push_back(Line(250, 317, 610, 317, 0));
    in.mLines.push_back(Line(380, 217, 380, 317, 1));
    NavGraph g;
    g.Build(in);
    const s32 floor = g.NodeAt(500, 317, false);
    ASSERT_GE(floor, 0);
    const s32 edge = Domain::AoStepOffEdge(g, 487, 214, false, g.Nodes()[floor].mLine);
    ASSERT_GE(edge, 0);
    const s32 call = Domain::AoCallDownCell(g, g.Edges()[edge]);
    ASSERT_GE(call, 0);
    EXPECT_GT(g.Nodes()[call].mX, 380);
}

// The ledge of 300..476,214 over the floor of 200..501,317, whose trap door of 501..525 (shut) leads on to the floor of 525..900: the
// follower at the ledge's end is called down from past the trap door, a floor it walks onto from where it lands. RuptureFarms'
// path 15, Secret A: #15016 at the end of the ledge of 1151..1476,1174 over the trap door of 1501..1525,1278; he waited at 1614 for
// it to come down by itself, "the Mudokon keeps wandering off".
TEST(BotAoSaves, AFollowerIsCalledDownFromPastAShutTrapDoorBesideWhereItLands)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 214, 476, 214, 0));
    in.mLines.push_back(Line(200, 317, 501, 317, 0));
    in.mLines.push_back(Line(525, 317, 900, 317, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 501, 317, 525, 337);
    trap.mSwitch = 11;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    // (the hoist at the ledge's end, as there: the fall off it lands on the trap door)
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 452, 215, 478, 322));
    NavGraph g;
    g.Build(in);
    const s32 his = g.NodeAt(614, 317, false, 8);
    ASSERT_GE(his, 0);
    ASSERT_NE(g.Nodes()[his].mLine, g.Nodes()[g.NodeAt(464, 317, false, 8)].mLine);
    // him on the floor past the trap door: it steps off the ledge's end, and he calls it from his floor
    const s32 edge = Domain::AoStepOffEdge(g, 464, 214, false, g.Nodes()[his].mLine);
    ASSERT_GE(edge, 0);
    EXPECT_EQ(g.Nodes()[g.Edges()[edge].mFrom].mY, 214);
    const s32 call = Domain::AoCallDownCell(g, g.Edges()[edge]);
    ASSERT_GE(call, 0);
    EXPECT_EQ(g.Nodes()[call].mY, 317);
    EXPECT_GT(g.Nodes()[call].mX, 525);
    EXPECT_LT(g.Nodes()[call].mTrapDoor, 0);
    // (a floor it can't walk onto from where it lands is still none: him up on the ledge with it)
    EXPECT_LT(Domain::AoStepOffEdge(g, 464, 214, false, g.Nodes()[g.NodeAt(364, 214, false, 8)].mLine), 0);
}

// Back on a bird portal's screen at 439,214 from bringing its doves back, the Mudokon chanted for from 489,317: his way down there is the
// fall off the ledge's end onto the trap door of 501..525, 65 off the portal of 579, which scares its doves off again: chanted for
// from where he is. RuptureFarms' path 15, Secret A: #15016, 20 chants from 1489,1278 opened nothing.
TEST(BotAoSaves, ChantedForFromWhereHeIsBackWhenTheWayOnScaresTheDoves)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 214, 476, 214, 0));
    in.mLines.push_back(Line(200, 317, 501, 317, 0));
    in.mLines.push_back(Line(525, 317, 900, 317, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 501, 317, 525, 337);
    trap.mSwitch = 11;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const NavGraph::EdgeCost cost = [](const NavEdge& e) -> s32
    { return e.mCost > 0 ? e.mCost : 1; };
    const s32 back = g.NodeAt(439, 214, false, 8);
    const s32 chant = g.NodeAt(489, 317, false, 8);
    ASSERT_GE(back, 0);
    ASSERT_GE(chant, 0);
    std::vector<s32> way;
    ASSERT_TRUE(g.FindPath(back, chant, cost, way));
    EXPECT_TRUE(RescueTask::ChantFromWhereBack(g, cost, back, chant, 579, 317, false));
    // (a portal further off: its doves stay, on to the cell as before)
    EXPECT_FALSE(RescueTask::ChantFromWhereBack(g, cost, back, chant, 700, 317, false));
    // (nor from a cell in their reach itself, nor to one)
    EXPECT_FALSE(RescueTask::ChantFromWhereBack(g, cost, g.NodeAt(539, 317, false, 8), chant, 579, 317, false));
    EXPECT_FALSE(RescueTask::ChantFromWhereBack(g, cost, back, g.NodeAt(539, 317, false, 8), 579, 317, false));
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

// The lead's chant cell is out of every flying mine's reach too (the chant is long): the Scrabanian Temple's path 6, #10002 chanted for from
// 390,317 under the mines' lap and hit
TEST(BotAoSaves, ALeadsChantCellIsOutOfEveryFlyingMinesReach)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(518, 213, 610, 213, 0));
    in.mLines.push_back(Line(150, 213, 398, 213, 0));
    in.mLines.push_back(Line(250, 320, 610, 320, 0));
    NavGraph plain;
    plain.Build(in);
    // a mine's track over the ledge's right part
    in.mLines.push_back(Line(300, 190, 398, 190, 8));
    in.mLines.push_back(Line(398, 190, 398, 195, 8));
    in.mLines.push_back(Line(398, 195, 300, 195, 8));
    in.mLines.push_back(Line(300, 195, 300, 190, 8));
    NavFeature mine = Feature(FeatureKind::eFlyingMine, 288, 166, 312, 190);
    mine.mA = 35;
    mine.mB = 1024;
    mine.mC = 2048;
    in.mFeatures.push_back(mine);
    NavGraph mined;
    mined.Build(in);
    const s32 mud = plain.NodeAt(600, 213, false, 12);
    ASSERT_GE(mud, 0);
    const s32 free = Domain::AoLeadByX(plain, mud, 576, 588, 213, false, nullptr);
    ASSERT_GE(free, 0);
    EXPECT_GT(plain.Nodes()[free].mX, 340);
    const s32 safe = Domain::AoLeadByX(mined, mud, 576, 588, 213, false, nullptr);
    ASSERT_GE(safe, 0);
    EXPECT_EQ(mined.Nodes()[safe].mY, 213);
    EXPECT_LT(mined.Nodes()[safe].mX, 275);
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

// AO save_all: a Mudokon on a ledge he can never get onto, its portal along that ledge on the next screen: told from a cell of
// its own screen he can get to and brought along its ledge by his x (RescueTask's lead by x), so the rescue is had from his
// region, not the Mudokon's. Not from a cell under a low ceiling (he can't speak crouched). The shape of the Paramonian
// Temple's path 2, Secret A. With a Paramite pack on the level he chants from: only in a path with meat, and the rescue
// spends a piece (thrown down on the screen he tells it from, RescueTask::PackMeatStep). Not with another Mudokon of its
// screen as near to the cell he tells it from (that one answers the hello).
TEST(BotAoSaves, AMudokonOnALedgeHeCantGetOntoIsToldFromItsScreenAndLedByX)
{
    const auto rescue = [](bool paramites, bool meat, s32& pre, s32& abeRegion, s32& mudRegion, s32& spend, bool other = false)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        // the screen of the portal: its ledge, walled on the left, and his floor under it, low at its right end
        in.mLines.push_back(Line(7642, 213, 7963, 213, 0));
        in.mLines.push_back(Line(7647, 58, 7647, 245, 1));
        in.mLines.push_back(Line(7325, 313, 8025, 313, 0));
        in.mLines.push_back(Line(7446, 102, 7446, 416, 1));
        in.mLines.push_back(Line(7746, 226, 7746, 290, 2));
        in.mLines.push_back(Line(7750, 288, 7955, 288, 3));
        // the Mudokon's screen: its ledge, walled on the right, and his floor under it, low under the ledge
        in.mLines.push_back(Line(8311, 210, 8604, 210, 0));
        in.mLines.push_back(Line(8596, 62, 8596, 288, 1));
        in.mLines.push_back(Line(8596, 70, 8596, 227, 2));
        in.mLines.push_back(Line(8275, 285, 8600, 285, 3));
        in.mLines.push_back(Line(8293, 315, 8960, 315, 0));
        in.mLines.push_back(Line(8796, 4, 8796, 445, 2));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8000, 8497, 189, 8521, 213));
        if (other)
        {
            // another on the ledge, nearer the cell he would tell it from
            world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8001, 8558, 189, 8582, 213));
        }
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 9000, 7672, 207, 7696, 231);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        if (paramites)
        {
            // a pack on his floor of the portal's screen, where he would chant from
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9100, 7839, 299, 7863, 323));
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9101, 7595, 299, 7619, 323));
        }
        if (meat)
        {
            Entity sack = MakeEntity(EntityKind::eRockSack, 9200, 8734, 140, 8758, 164);
            sack.mInputs[1] = 1;
            world.mEntities.push_back(sack);
        }
        const s32 abe = g.NodeAt(8657, 315, false, 30);
        const s32 mud = g.NodeAt(8507, 210, false, 30);
        ASSERT_GE(abe, 0);
        ASSERT_GE(mud, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        abeRegion = d.mRegions[abe] + 1;
        mudRegion = d.mRegions[mud] + 1;
        pre = -1;
        spend = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName == "Rescue Mudokon#8000 via BirdPortal#9000" && a.mPre[0].mKey == Key::kRegion)
            {
                pre = a.mPre[0].mValue;
                spend = a.mSpend.mKey == Key::kMeat ? a.mSpend.mValue : 0;
            }
        }
    };
    s32 pre = 0;
    s32 abeRegion = 0;
    s32 mudRegion = 0;
    s32 spend = 0;
    rescue(false, false, pre, abeRegion, mudRegion, spend);
    ASSERT_NE(abeRegion, mudRegion);
    EXPECT_EQ(pre, abeRegion);
    EXPECT_EQ(spend, 0);
    // Paramites that team up on the level he would chant from, and no meat in the path: not from his region
    rescue(true, false, pre, abeRegion, mudRegion, spend);
    EXPECT_NE(pre, abeRegion);
    // with meat in the path: from his region, a piece spent on them
    rescue(true, true, pre, abeRegion, mudRegion, spend);
    EXPECT_EQ(pre, abeRegion);
    EXPECT_EQ(spend, 1);
    // another Mudokon nearer the cell he would tell it from: not from his region
    rescue(false, false, pre, abeRegion, mudRegion, spend, true);
    EXPECT_NE(pre, abeRegion);
}

// AO save_all: the cell he leads a Mudokon by from where he tells it (above) is had from there off the floors a Scrab gets at
// (Domain::ClearOfScrabs): not when every way is past one; when no way of the graph goes there it is left to the plan
TEST(BotAoSaves, TheLeadCellIsHadFromTheTellCellOffAScrabsFloor)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(2288, 1240, 2663, 1240, 0));
    in.mLines.push_back(Line(2288, 1000, 2663, 1000, 0));
    NavGraph g;
    g.Build(in);
    // the cells at the ends of the first floor, and one of the floor above it, too high to get onto
    s32 up = -1;
    s32 far = -1;
    s32 apart = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Nodes().size()); i++)
    {
        const NavNode& n = g.Nodes()[static_cast<std::size_t>(i)];
        if (n.mY > 1100 && (up < 0 || n.mX < g.Nodes()[static_cast<std::size_t>(up)].mX))
        {
            up = i;
        }
        if (n.mY > 1100 && (far < 0 || n.mX > g.Nodes()[static_cast<std::size_t>(far)].mX))
        {
            far = i;
        }
        if (n.mY < 1100)
        {
            apart = i;
        }
    }
    ASSERT_GE(up, 0);
    ASSERT_GE(far, 0);
    ASSERT_GE(apart, 0);
    ASSERT_LT(g.Nodes()[static_cast<std::size_t>(up)].mX, 2450);
    ASSERT_GT(g.Nodes()[static_cast<std::size_t>(far)].mX, 2500);
    World world;
    ASSERT_TRUE(Domain::Walks(g, world, up, far, false));
    EXPECT_TRUE(Domain::ClearOfScrabs(g, world, up, far));
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 1;
    scrab.mX1 = 2463;
    scrab.mX2 = 2487;
    scrab.mY1 = 1220;
    scrab.mY2 = 1244;
    world.mEntities.push_back(scrab);
    // along its floor: past the Scrab
    EXPECT_FALSE(Domain::ClearOfScrabs(g, world, up, far));
    // a floor no way of the graph goes to: left to the plan
    EXPECT_TRUE(Domain::ClearOfScrabs(g, world, up, apart));
}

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

// AO: the Scrab's beat times the go only where it is short: no more than a Scrab walks (2.4 a frame) while he is on its floor. On the
// Scrabanian Temple's long floor to the bells the sum of the frames to spare decides
TEST(BotScrab, TheBeatTimesTheGoOnlyOnAFloorNoLongerThanAScrabWalksWhileHeIsOnIt)
{
    EXPECT_TRUE(ScrabWaryTask::ShortBeat(125, 122));
    EXPECT_TRUE(ScrabWaryTask::ShortBeat(290, 122));
    EXPECT_FALSE(ScrabWaryTask::ShortBeat(1100, 329));
    const NavInput in = TempleSecretCInput(true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1564, 694);
    const NavGraph& nav = bot.Nav();
    const std::vector<char> hot(nav.Nodes().size(), 1);
    const NavNode& land = nav.Nodes()[static_cast<std::size_t>(NodeNear(nav, 1514, 795))];
    // the floor's far end from a goal to the left: its right end under the wall at 1628, 14 short of it
    EXPECT_EQ(ScrabWaryTask::FloorEnd(nav, land, hot, -1), 1614);
}

// AO: "follow me" is said when the Scrab turns or stands at the near end of its beat, far enough from the other end for the go to come
// after the word (about 60 frames) and within the 150 idle frames a follower waits for it
TEST(BotScrab, TheGoalOfTheGoMomentIsWhereTheWayLeavesTheFloorNotWhereTheWholeWayEnds)
{
    const NavInput in = TempleSecretCInput(true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1564, 694);
    const NavGraph& nav = bot.Nav();
    const NavNode& top = nav.Nodes()[static_cast<std::size_t>(NodeNear(nav, 1564, 694))];
    s32 fall = -1;
    for (s32 k = top.mFirstEdge; k < top.mFirstEdge + top.mEdgeCount && fall < 0; k++)
    {
        fall = nav.Edges()[static_cast<std::size_t>(k)].mKind == EdgeKind::eFall ? k : -1;
    }
    ASSERT_GE(fall, 0);
    const NavNode& land = nav.Nodes()[nav.Edges()[static_cast<std::size_t>(fall)].mTo];
    // a walk along the landing's floor, then a target on another floor far off (as the far side of a portal is)
    s32 walk = -1;
    for (s32 k = land.mFirstEdge; k < land.mFirstEdge + land.mEdgeCount && walk < 0; k++)
    {
        const NavEdge& e = nav.Edges()[static_cast<std::size_t>(k)];
        walk = e.mKind == EdgeKind::eWalk && nav.Nodes()[e.mTo].mLine == land.mLine && nav.Nodes()[e.mTo].mX != land.mX ? k : -1;
    }
    ASSERT_GE(walk, 0);
    s32 far = -1;
    for (std::size_t n = 0; n < nav.Nodes().size() && far < 0; n++)
    {
        far = nav.Nodes()[n].mLine != land.mLine && std::abs(nav.Nodes()[n].mX - land.mX) > 200 && nav.Nodes()[n].mX != nav.Nodes()[nav.Edges()[static_cast<std::size_t>(walk)].mTo].mX ? static_cast<s32>(n) : -1;
    }
    ASSERT_GE(far, 0);
    const s32 goal = ScrabWaryTask::GoalOnFloor(nav, {fall, walk}, land, far);
    EXPECT_EQ(goal, nav.Nodes()[nav.Edges()[static_cast<std::size_t>(walk)].mTo].mX);
    EXPECT_NE(goal, nav.Nodes()[static_cast<std::size_t>(far)].mX);
}

TEST(BotScrab, TheGoalOfTheGoMomentIsWhereAPortalOnTheWayStandsNotWhereItsEdgeStarts)
{
    // The portal's middle is 438; the edge into it starts from the cell two cells off at 487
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
    const s32 near = g.NodeAt(487, 360, false);
    const s32 far = g.NodeAt(1612, 460, false);
    ASSERT_GE(near, 0);
    ASSERT_GE(far, 0);
    const NavEdge* edge = FindEdge(g, near, far, EdgeKind::ePortal);
    ASSERT_NE(edge, nullptr);
    const s32 index = static_cast<s32>(edge - g.Edges().data());
    EXPECT_EQ(ScrabWaryTask::GoalOnFloor(g, {index, index}, g.Nodes()[static_cast<std::size_t>(near)], far), 438);
}

TEST(BotScrab, TheGoalOfTheGoMomentIsTheWholeWaysEndWhenTheWayLeavesTheLandingAtOnce)
{
    // a running jump from the landing's own cell: nothing along the floor, the side is the end of the way's
    const NavInput in = TempleSecretCInput(true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1564, 694);
    const NavGraph& nav = bot.Nav();
    const NavNode& top = nav.Nodes()[static_cast<std::size_t>(NodeNear(nav, 1564, 694))];
    s32 fall = -1;
    for (s32 k = top.mFirstEdge; k < top.mFirstEdge + top.mEdgeCount && fall < 0; k++)
    {
        fall = nav.Edges()[static_cast<std::size_t>(k)].mKind == EdgeKind::eFall ? k : -1;
    }
    ASSERT_GE(fall, 0);
    const NavNode& land = nav.Nodes()[nav.Edges()[static_cast<std::size_t>(fall)].mTo];
    s32 jump = -1;
    for (s32 k = land.mFirstEdge; k < land.mFirstEdge + land.mEdgeCount && jump < 0; k++)
    {
        jump = nav.Edges()[static_cast<std::size_t>(k)].mKind == EdgeKind::eRunJump && nav.Edges()[static_cast<std::size_t>(k)].mLeft ? k : -1;
    }
    ASSERT_GE(jump, 0);
    const NavNode& to = nav.Nodes()[nav.Edges()[static_cast<std::size_t>(jump)].mTo];
    EXPECT_LT(ScrabWaryTask::GoalOnFloor(nav, {fall, jump}, land, nav.Edges()[static_cast<std::size_t>(jump)].mTo), land.mX);
    EXPECT_EQ(ScrabWaryTask::GoalOnFloor(nav, {fall, jump}, land, nav.Edges()[static_cast<std::size_t>(jump)].mTo), to.mX);
}

TEST(BotScrab, TheTellIsSaidWhereTheScrabTurnsAtTheNearEndOfItsBeatNotNearTheFarEnd)
{
    const auto tell = [](s32 scrabX, s32 motion)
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
        world.mScrabs.push_back(scrab);
        const NavGraph& nav = bot.Nav();
        const std::vector<char> hot = ScrabWaryTask::Hot(bot);
        const NavNode& top = nav.Nodes()[static_cast<std::size_t>(NodeNear(nav, 1564, 694))];
        for (s32 k = top.mFirstEdge; k < top.mFirstEdge + top.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(k)];
            if (e.mKind == EdgeKind::eFall && e.mLeft)
            {
                return ScrabWaryTask::GoMoment(bot, e, hot, 315, nullptr, 400, 36, true);
            }
        }
        return false;
    };
    EXPECT_TRUE(tell(1520, 104));
    EXPECT_TRUE(tell(1520, 0));
    // too near the far end: the go would come before the word is said
    EXPECT_FALSE(tell(1600, 104));
    EXPECT_FALSE(tell(1570, 0));
    // walking is the go, not the word
    EXPECT_FALSE(tell(1520, 102));
}

// AO: no go while the word is half said, and the word is said again to one that already follows once its last word is long ago
TEST(BotScrab, NoGoInMidTellAndTheWordIsSaidAgainToOneThatFollows)
{
    const auto first = [](bool follows, s32 scrabX, s32 motion, u32 later)
    {
        const NavInput in = TempleSecretCInput(true);
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 1564, 694);
        World& world = BotTestAccess::TheWorld(bot);
        world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1566, 771, 1590, 795));
        Entity mud = MakeEntity(EntityKind::eMudokon, 8009, 1390, 670, 1414, 695);
        mud.mLive = true;
        mud.mLiveX = 1402;
        mud.mLiveY = 694;
        mud.mFollowing = follows;
        world.mEntities.push_back(mud);
        ScrabAt scrab;
        scrab.mId = 8011;
        scrab.mX = scrabX;
        scrab.mY = 795;
        scrab.mMotion = motion;
        scrab.mFacesLeft = false;
        world.mScrabs.push_back(scrab);
        ScrabWaryTask task("over its floor", NodeNear(bot.Nav(), 315, 694), 0, 0);
        task.SetSay(8009);
        u32 spoke = 0;
        bool moved = false;
        for (u32 i = 0; i <= later; i += 2)
        {
            BotTestAccess::Put(bot, 1564, 694);
            BotTestAccess::FaceLeft(bot, true);
            const TaskStep step = task.Next(bot, "");
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                spoke |= step.mPrim.mBits & (Btn::eSpeak1 | Btn::eSpeak2);
                moved = moved || (step.mPrim.mKind != Prim::Kind::eWait && step.mPrim.mKind != Prim::Kind::ePress && step.mPrim.mKind != Prim::Kind::eFace);
            }
        }
        return std::make_pair(spoke, moved);
    };
    // the go moment (22 short of the floor's end, walking away) with the Mudokon not told yet: no go, the Scrab is waited out
    EXPECT_FALSE(first(false, 1550, 102, 0).second);
    EXPECT_EQ(first(false, 1550, 102, 0).first, 0u);
    // the Scrab turning at the near end: the hello (the follow me comes once it listens, which the scene does not play)
    EXPECT_EQ(first(false, 1520, 104, 200).first, static_cast<u32>(Btn::eSpeak1));
    // one that follows, the Scrab turning at the near end: nothing said at first, the follow me alone (no hello that would stop it to listen)
    // once the last word is long ago
    EXPECT_EQ(first(true, 1520, 104, 20).first, 0u);
    EXPECT_EQ(first(true, 1520, 104, 200).first, static_cast<u32>(Btn::eSpeak2));
}

// AO: with a Scrab's beat deciding the go the round is not given up before one round of the usual wait (a full round of the Scrab)
TEST(BotScrab, AShortBeatBetweenTwoLedgesIsNotGoneForAnywayNorGivenUpBeforeOneRound)
{
    EXPECT_FALSE(ScrabWaryTask::BeatAllowsGoAnyway(true, 299, 300));
    EXPECT_FALSE(ScrabWaryTask::BeatAllowsGoAnyway(true, 150, 300));
    EXPECT_TRUE(ScrabWaryTask::BeatAllowsGoAnyway(true, 300, 300));
    EXPECT_TRUE(ScrabWaryTask::BeatAllowsGoAnyway(false, 300, 300));
}

// AO: a stint's walk runs to its cell: a portal on the way is the plan's next step, unless it comes out at the cell's x
TEST(BotScrab, AStintDoesNotLeaveByAPortalThatComesOutElsewhere)
{
    EXPECT_TRUE(ScrabWaryTask::BansPortalEdge(false, EdgeKind::ePortal, 3487, 315));
    EXPECT_FALSE(ScrabWaryTask::BansPortalEdge(false, EdgeKind::ePortal, 315, 315));
    EXPECT_FALSE(ScrabWaryTask::BansPortalEdge(true, EdgeKind::ePortal, 3487, 315));
    EXPECT_FALSE(ScrabWaryTask::BansPortalEdge(false, EdgeKind::eWalk, 3487, 315));
}

// AO: once set out over a Scrab's floor the jumps are chained at a run
TEST(BotScrab, OnceSetOutOverAScrabsFloorTheJumpsAreChainedAtARun)
{
    EXPECT_TRUE(ScrabWaryTask::HurryOnTheFloor(false, true, 1000));
    EXPECT_FALSE(ScrabWaryTask::HurryOnTheFloor(false, true, 0));
    EXPECT_FALSE(ScrabWaryTask::HurryOnTheFloor(false, false, 1000));
    EXPECT_FALSE(ScrabWaryTask::HurryOnTheFloor(true, true, 1000));
}

// AO: the last way out: a running jump into his own open bird portal, from 60 before it, only once the game's three cells reach it
TEST(BotScrab, ARunningJumpIntoHisOpenPortalIsTakenFromSixtyBeforeIt)
{
    NavInput in = TempleSecretCInput(true);
    in.mLines.push_back(Line(3194, 783, 3861, 783, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 1591, 771, 1615, 795);
    portal.mDir = 0;
    portal.mSwitch = 1;
    portal.mCamera = 257;
    portal.mDestCamera = 259;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 3475, 760, 3500, 783);
    out.mCamera = 259;
    in.mFeatures.push_back(out);
    const auto jump = [&in](bool open, s32 abeX, s32* takeoff)
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, abeX, 794);
        World& world = BotTestAccess::TheWorld(bot);
        if (open)
        {
            RockAt at;
            at.mX = 1603;
            at.mY = 770;
            world.mPortalsOpen.push_back(at);
        }
        const NavGraph& nav = bot.Nav();
        for (const NavEdge& e : nav.Edges())
        {
            if (e.mKind == EdgeKind::ePortal)
            {
                return GoToTask::PortalJump(world, nav, e, abeX, false, false, takeoff);
            }
        }
        return false;
    };
    s32 takeoff = 0;
    EXPECT_TRUE(jump(true, 1464, &takeoff));
    EXPECT_EQ(takeoff, 1531);
    EXPECT_FALSE(jump(false, 1464, &takeoff));
    // too far short of it: the walk to its cell comes first
    EXPECT_FALSE(jump(true, 1264, &takeoff));
}

// AO: a Mudokon over a Scrab's floor on another screen is told from the nearest ledge of its screen out of every Scrab's reach
TEST(BotRescue, AMudokonOverAScrabsFloorIsToldFromTheNearestLedgeOutOfItsReach)
{
    const auto ledge = [](s32 scrabY, s32* reached)
    {
        const NavInput in = TempleSecretCInput(true);
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 315, 694);
        World& world = BotTestAccess::TheWorld(bot);
        world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1566, scrabY - 24, 1590, scrabY));
        ScrabAt scrab;
        scrab.mId = 8011;
        scrab.mX = 1564;
        scrab.mY = scrabY;
        world.mScrabs.push_back(scrab);
        const NavGraph& nav = bot.Nav();
        const s32 safe = RescueTask::SafeLedge(bot, nav.Nodes()[static_cast<std::size_t>(NodeNear(nav, 1564, 694))].mHalf, nav.CameraOf(1402, 689), 1402, 694);
        *reached = safe >= 0 && Domain::ScrabReaches(nav, world, nav.Nodes()[static_cast<std::size_t>(safe)].mX, nav.Nodes()[static_cast<std::size_t>(safe)].mY, nav.Nodes()[static_cast<std::size_t>(safe)].mHalf, false);
        return safe >= 0 ? nav.Nodes()[static_cast<std::size_t>(safe)].mX : -1;
    };
    s32 reached = 0;
    // the Scrab on its floor under the ledge: the ledge over it is out of its reach and the one to tell from
    EXPECT_EQ(ledge(795, &reached), 1564);
    EXPECT_EQ(reached, 0);
    // a Scrab up on the ledge itself: it reaches it, so not that one
    const s32 other = ledge(694, &reached);
    EXPECT_NE(other, 1564);
    EXPECT_EQ(reached, 0);
}

// AO: his own bird portal on the floor a Scrab is to be drawn onto is chanted open first, from his ledge (a Scrab within 75 of an idle
// portal scares its doves for good, an open one stays open), then the Scrab is waited for as before
TEST(BotScrab, HisOwnPortalOnTheScrabsFloorIsChantedOpenFirst)
{
    NavInput in = TempleSecretCInput(true);
    in.mLines.push_back(Line(3194, 783, 3861, 783, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 1591, 771, 1615, 795);
    portal.mDir = 0;
    portal.mSwitch = 1;
    portal.mCamera = 257;
    portal.mDestCamera = 259;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 3475, 760, 3500, 783);
    out.mCamera = 259;
    in.mFeatures.push_back(out);
    const auto chants = [&in](bool open)
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 1564, 694);
        World& world = BotTestAccess::TheWorld(bot);
        world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1302, 771, 1326, 795));
        ScrabAt scrab;
        scrab.mId = 8011;
        scrab.mX = 1314;
        scrab.mY = 795;
        world.mScrabs.push_back(scrab);
        // (its doves are there: an idle portal seen)
        RockAt idle;
        idle.mX = 1603;
        idle.mY = 795;
        world.mAoPortalsIdle.push_back(idle);
        if (open)
        {
            RockAt at;
            at.mX = 1603;
            at.mY = 770;
            world.mPortalsOpen.push_back(at);
        }
        ScrabWaryTask task("over its floor", NodeNear(bot.Nav(), 315, 694), 0, 0);
        const TaskStep step = task.Next(bot, "");
        return step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eWait && (step.mPrim.mBits & Btn::eChant) != 0;
    };
    EXPECT_TRUE(chants(false));
    EXPECT_FALSE(chants(true));
}

// Down off the ledge by the fall that leaves the run-up for the jump over the gap, not the hop that lands on the take-off cell
TEST(BotScrab, TheDropBeforeAJumpIsTheFallNotTheHopThatLandsOnItsTakeOff)
{
    const NavInput in = TempleSecretCInput(true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1564, 694);
    const NavGraph& nav = bot.Nav();
    const s32 top = NodeNear(nav, 1564, 694);
    ASSERT_GE(top, 0);
    const std::vector<char> hot(nav.Nodes().size(), 1);
    s32 hop = -1;
    s32 jump = -1;
    s32 fall = -1;
    for (s32 k = 0; k < static_cast<s32>(nav.Edges().size()); k++)
    {
        const NavEdge& e = nav.Edges()[k];
        if (e.mFrom == top && e.mKind == EdgeKind::eHop)
        {
            hop = k;
        }
        if (e.mFrom == top && e.mKind == EdgeKind::eFall)
        {
            fall = k;
        }
    }
    ASSERT_GE(hop, 0);
    ASSERT_GE(fall, 0);
    for (s32 k = 0; k < static_cast<s32>(nav.Edges().size()); k++)
    {
        if (nav.Edges()[k].mFrom == nav.Edges()[hop].mTo && nav.Edges()[k].mKind == EdgeKind::eRunJump)
        {
            jump = k;
        }
    }
    ASSERT_GE(jump, 0);
    EXPECT_EQ(ScrabWaryTask::FallInsteadOfHop(nav, {hop, jump}, hot), fall);
    // by the fall already, or not onto a jump: nothing to change
    EXPECT_EQ(ScrabWaryTask::FallInsteadOfHop(nav, {fall, jump}, hot), -1);
    EXPECT_EQ(ScrabWaryTask::FallInsteadOfHop(nav, {hop}, hot), -1);
}

// AO save_all: a Mudokon on a ledge he can never get onto, its portal along that ledge on the next screen, and between his ledges
// the floor of a loose Scrab, with a gap each side: told from his ledge, led along its by his x over the Scrab's floor to the ledge
// across the gap (a timed stint, ScrabWaryTask) and chanted for from there, so the rescue is had from his region. Not when there
// is no ledge across to be chanted from. The shape of the Scrabanian Temple's path 8, Secret C.
TEST(BotAoSaves, AMudokonLedOverAScrabsFloorBetweenTwoLedgesIsPlanned)
{
    const auto rescue = [](bool farLedge, s32& pre, s32& abeRegion)
    {
        const NavInput in = TempleSecretCInput(farLedge);
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8000, 1302, 671, 1326, 695));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 9000, 553, 670, 577, 694);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 8011, 1236, 771, 1260, 795));
        ScrabAt scrab;
        scrab.mId = 8011;
        scrab.mX = 1248;
        scrab.mY = 795;
        scrab.mFacesLeft = false;
        world.mScrabs.push_back(scrab);
        const s32 abe = g.NodeAt(1614, 694, false, 30);
        const s32 mud = g.NodeAt(1314, 695, false, 30);
        ASSERT_GE(abe, 0);
        ASSERT_GE(mud, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        abeRegion = d.mRegions[abe] + 1;
        pre = -1;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName == "Rescue Mudokon#8000 via BirdPortal#9000" && a.mPre[0].mKey == Key::kRegion)
            {
                pre = a.mPre[0].mValue;
            }
        }
    };
    s32 pre = 0;
    s32 abeRegion = 0;
    rescue(true, pre, abeRegion);
    EXPECT_EQ(pre, abeRegion);
    rescue(false, pre, abeRegion);
    EXPECT_NE(pre, abeRegion);
}

// AO save_all: two Paramites about on his level of his screen are a pack that has him as he comes out of a bird portal (its edges
// are banned for the visit, GoToTask's arrival); one alone, ones still up their webs, one taken over or one on another floor are not
TEST(BotAoSaves, ParamitesAboutByAPortalsExitAreAPack)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7325, 313, 8025, 313, 0));
    NavGraph g;
    g.Build(in);
    World world;
    const auto para = [](s32 x, s32 y, s32 brain)
    {
        ParamiteAt p;
        p.mX = x;
        p.mY = y;
        p.mBrain = brain;
        return p;
    };
    world.mParamites.push_back(para(7483, 313, 0));
    EXPECT_FALSE(GoToTask::PackAwakeAt(world, g, 7508, 313, false));
    // the second up its web: not yet
    world.mParamites.push_back(para(7583, 98, 3));
    EXPECT_FALSE(GoToTask::PackAwakeAt(world, g, 7508, 313, false));
    // down on his floor: a pack
    world.mParamites.push_back(para(7608, 313, 2));
    EXPECT_TRUE(GoToTask::PackAwakeAt(world, g, 7508, 313, false));
    // on another screen: not about him
    world.mParamites.back().mX = 8300;
    EXPECT_FALSE(GoToTask::PackAwakeAt(world, g, 7508, 313, false));
}

// AO save_all: a bird portal whose doves are gone is come back to by way of the nearest cell off its screen that is had
// without a bird portal (GoToTask::DovesOffStep): through the tube onto the next screen, not back out through the portal.
TEST(BotAoSaves, ABirdPortalsDovesAreBroughtBackOffItsScreen)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7325, 313, 8025, 313, 0));
    in.mLines.push_back(Line(8025, 313, 8293, 315, 0));
    in.mLines.push_back(Line(8293, 315, 8960, 315, 0));
    NavGraph g;
    g.Build(in);
    NavFeature portal;
    portal.mKind = FeatureKind::ePortal;
    portal.mX1 = 7435;
    portal.mX2 = 7459;
    portal.mY2 = 313;
    const s32 cur = g.NodeAt(7583, 313, false, 30);
    ASSERT_GE(cur, 0);
    const s32 off = GoToTask::DovesOffCell(g, [](const NavEdge& e) -> s32 { return e.mCost; }, cur, portal);
    ASSERT_GE(off, 0);
    EXPECT_NE(g.CameraOf(g.Nodes()[static_cast<std::size_t>(off)].mX, 308), g.CameraOf(7447, 308));
    EXPECT_GT(g.Nodes()[static_cast<std::size_t>(off)].mX, 8192);
    EXPECT_LT(g.Nodes()[static_cast<std::size_t>(off)].mX, 8500);
    // none off its screen: -1
    NavInput one = in;
    one.mLines.resize(1);
    NavGraph g1;
    g1.Build(one);
    EXPECT_LT(GoToTask::DovesOffCell(g1, [](const NavEdge& e) -> s32 { return e.mCost; }, g1.NodeAt(7583, 313, false, 30), portal), 0);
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
    // (doors of the level want both switches: Domain::SwitchIsRead)
    world.mLevelWants = {85, 46};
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
    // (doors of the level want both switches: Domain::SwitchIsRead)
    world.mLevelWants = {85, 46};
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

// ---- the open piece of a way down onto a Slig's floor (OpenPiece, research/ae_mines5_plan.md) ----

// The Mines' path 5: a ledge at 2312,620 over the floor of 720 where the mine car stands at 2287, two Sligs on 2550..2775 (stops two cells
// short), his screen 2250..2625
static const OpenPiece::Screen kMinesScreen = {2250, 2625};

static OpenPiece::Slig PieceSlig(s32 x, bool left, s32 motion, s32 pause, s32 now = -1)
{
    OpenPiece::Slig z;
    z.mX = x;
    z.mFacingLeft = left;
    z.mLeftEnd = 2550;
    z.mRightEnd = 2775;
    z.mPhase = OpenPiece::PhaseOf(motion, std::abs(x - 2550) <= 50 || std::abs(x - 2775) <= 50);
    z.mPauseLeft = pause;
    z.mPauseRight = pause;
    z.mPauseNow = now;
    return z;
}

static NavInput MinesFiveInput()
{
    NavInput in;
    in.mIsAe = true;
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

static SligAt MinesSligAt(s32 x, bool left, s32 motion, s32 pause, s32 now = 0)
{
    SligAt s = GuardAt(x, 719, left, motion);
    s.mBeatMin = 2550;
    s.mBeatMax = 2775;
    s.mPauseLeft = pause;
    s.mPauseRight = pause;
    s.mPauseLeftNow = now;
    return s;
}

// The edges of the way down from the ledge: the let-down at the hoist, the hop off its end, then the way along the floor to the car
struct MinesWays
{
    NavGraph mNav;
    std::vector<s32> mLetDown;
    std::vector<s32> mHop;
};

static void BuildMinesWays(MinesWays& w, bool car)
{
    w.mNav.Build(MinesFiveInput());
    const NavGraph& g = w.mNav;
    s32 letDown = -1;
    s32 hop = -1;
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        const NavEdge& e = g.Edges()[i];
        const NavNode& from = g.Nodes()[static_cast<std::size_t>(e.mFrom)];
        const NavNode& to = g.Nodes()[static_cast<std::size_t>(e.mTo)];
        if (from.mY < 650 && to.mY > 700)
        {
            if (e.mKind == EdgeKind::eHoistDown)
            {
                letDown = static_cast<s32>(i);
            }
            if (e.mKind == EdgeKind::eHop && hop < 0 && to.mX > from.mX)
            {
                hop = static_cast<s32>(i);
            }
        }
    }
    (void)car;
    ASSERT_GE(letDown, 0) << g.Text();
    ASSERT_GE(hop, 0) << g.Text();
    const s32 carNode = g.NodeAt(2287, 720, false);
    for (const s32 first : {letDown, hop})
    {
        std::vector<s32> rest;
        ASSERT_TRUE(g.FindPath(g.Edges()[static_cast<std::size_t>(first)].mTo, carNode, nullptr, rest)) << g.Text();
        std::vector<s32>& path = first == letDown ? w.mLetDown : w.mHop;
        path.push_back(first);
        path.insert(path.end(), rest.begin(), rest.end());
    }
}

static Entity MineCarAt2287()
{
    return MakeEntity(EntityKind::eMineCar, 2000, 2262, 680, 2312, 720);
}

// OpenPiece step 1: a Slig walks 25/9 px a frame at full size: one 112 px beyond the screen's edge, walking at it, is on it in 40 frames
// (the bot counted 2 and 2.4 px a frame: 56 and 46)
TEST(BotOpenPiece, SligWalk_FullSizeIs25Over9)
{
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2624 + 112, true, 2, 30), kMinesScreen), 40);
    EXPECT_EQ(OpenPiece::Walk(25, false), 9);
    // half size: half the pace
    EXPECT_EQ(OpenPiece::Walk(25, true), 18);
    // one off the screen walking away: to its end (two cells short), its least stand, and back to the edge
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2700, false, 2, 30), kMinesScreen), OpenPiece::Walk(25, false) + 30 + OpenPiece::kTurn + OpenPiece::Walk(101, false));
    // on the screen, or in a shot, a word, a run or a slide: nothing is certain
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 0, 220), kMinesScreen), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2700, false, 28, 30), kMinesScreen), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2700, false, 4, 30), kMinesScreen), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2700, false, 8, 30), kMinesScreen), 0);
    // a stand at the far end: what is left of it, then the walk back
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2737, false, 0, 30, 20), kMinesScreen), 20 + OpenPiece::kTurn + OpenPiece::Walk(2737 - 2624, false));
}

// OpenPiece, a Slig on his screen with its back to all of the piece, stood out a timer that is read (the Mines' A at 2587, 220 frames; a
// Slig that turns where it stands by its timer, Bonewerkz' landing): certain for what is left of it and its turn, and for no other state of
// one on the screen. (Hop down onto a Slig's back: the old HopOnBack and SligBehindWayOn did this by hand.)
TEST(BotOpenPiece, AStandWithItsBackTurnedOnTheScreenIsCertainForTheTimerLeft)
{
    const OpenPiece::Screen piece = {2250, 2625, 2287, 2312};
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 0, 220, 200), piece), 200 + OpenPiece::kTurn);
    // facing him, or no timer read, or walking, or in a turn: nothing
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, true, 0, 220, 200), piece), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 0, 220, -1), piece), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 2, 220, 200), piece), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 5, 220, 200), piece), 0);
    // a Slig with no beat that turns on the spot by its timer (IdleLeftNow), its back to him
    OpenPiece::Slig spot;
    spot.mX = 2400;
    spot.mFacingLeft = false;
    spot.mPhase = OpenPiece::Phase::eStand;
    spot.mIdleNow = 90;
    EXPECT_EQ(OpenPiece::FramesCertain(spot, piece), 90 + OpenPiece::kTurn);
}

// OpenPiece step 1, the twelve moments of research/ae_mines5_plan.md section 11a (each W: the Sligs 3 frames before the Down press that
// begins the let-down, the trace of lt/relive_comb2r; A has stood 220, B 30..59; the trace carries no stand timer). The ones that were shot
// (W 150, 200, 400) are refused. So are the other nine: in each one Slig is on the screen (A at 2587 in nine) or in a run, a slide or a
// word (W 1, 50, 100), and nothing is certain of those. The bound allows none of the twelve by the trace alone: a window comes when both are
// off the screen, which the Sligs do each cycle.
TEST(BotOpenPiece, TheTwelveMomentsOfTheLetDownAreRefusedWhereNothingIsCertain)
{
    struct Moment
    {
        s32 mW;
        OpenPiece::Slig mA;
        OpenPiece::Slig mB;
        bool mShot;
    };
    const std::vector<Moment> moments = {
        {1, PieceSlig(2637, true, 8, 220), PieceSlig(2787, false, 5, 30), false},
        {50, PieceSlig(2674, false, 4, 220), PieceSlig(2587, true, 28, 30), false},
        {100, PieceSlig(2655, true, 4, 220), PieceSlig(2734, false, 8, 30), false},
        {150, PieceSlig(2587, false, 0, 220), PieceSlig(2589, true, 8, 30), true},
        {200, PieceSlig(2587, false, 0, 220), PieceSlig(2587, false, 5, 30), true},
        {250, PieceSlig(2587, false, 0, 220), PieceSlig(2587, true, 5, 30), false},
        {300, PieceSlig(2587, false, 0, 220), PieceSlig(2706, false, 2, 30), false},
        {350, PieceSlig(2587, false, 5, 220), PieceSlig(2737, false, 0, 30), false},
        {400, PieceSlig(2587, true, 0, 220), PieceSlig(2645, true, 2, 30), true},
        {450, PieceSlig(2587, true, 0, 220), PieceSlig(2587, true, 0, 30), false},
        {500, PieceSlig(2587, true, 0, 220), PieceSlig(2664, false, 2, 30), false},
        {550, PieceSlig(2587, true, 0, 220), PieceSlig(2737, false, 0, 30), false},
    };
    s32 allowedOfTheNine = 0;
    for (const Moment& m : moments)
    {
        const bool fits = OpenPiece::Fits({m.mA, m.mB}, kMinesScreen, 82);
        if (m.mShot)
        {
            EXPECT_FALSE(fits) << "W " << m.mW;
        }
        else
        {
            allowedOfTheNine += fits ? 1 : 0;
        }
    }
    EXPECT_EQ(allowedOfTheNine, 0);
}

// OpenPiece step 1: the same Sligs with both off the screen and walking away are let go at a window
TEST(BotOpenPiece, PieceFits_LetDownAsBothLeave)
{
    // both off the screen, walking away: A at its far end (a stand of 220), B walking off from just past the edge: the 82 frames and 10 fit
    EXPECT_TRUE(OpenPiece::Fits({PieceSlig(2700, false, 2, 220), PieceSlig(2630, false, 2, 30)}, kMinesScreen, 82));
    // one standing at the far end with 5 frames left: not
    EXPECT_FALSE(OpenPiece::Fits({PieceSlig(2700, false, 2, 220), PieceSlig(2737, false, 0, 30, 5)}, kMinesScreen, 82));
    // one walking at the screen: not
    EXPECT_FALSE(OpenPiece::Fits({PieceSlig(2700, false, 2, 220), PieceSlig(2700, true, 2, 30)}, kMinesScreen, 82));
}

// OpenPiece step 1: the hop way (hop, the run back along the floor, the car) never fits, whatever state the Sligs are in: B is off the screen
// for 100 frames and a bit at the most by its least stand, the way needs 100 or more
TEST(BotOpenPiece, PieceFits_NeverForTheHop)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {});
    const GoToTask::OpenVerdict hop = GoToTask::OpenPieceGo(bot, w.mHop);
    EXPECT_GE(hop.mFrames, 100);
    const GoToTask::OpenVerdict letDown = GoToTask::OpenPieceGo(bot, w.mLetDown);
    EXPECT_LT(letDown.mFrames, hop.mFrames);
    EXPECT_GE(letDown.mFrames, 70);
    EXPECT_LE(letDown.mFrames, 95);
    // every state of B: where it is, either way, standing with any time left, walking
    for (s32 x = 2625; x <= 2737; x += 2)
    {
        for (const bool left : {false, true})
        {
            for (s32 now = -1; now <= 59; now += 4)
            {
                EXPECT_FALSE(OpenPiece::Fits({PieceSlig(x, left, 0, 30, now)}, kMinesScreen, hop.mFrames)) << x << " " << left << " " << now;
                EXPECT_FALSE(OpenPiece::Fits({PieceSlig(x, left, 2, 30, now)}, kMinesScreen, hop.mFrames)) << x << " " << left << " " << now;
            }
        }
    }
}

// OpenPiece step 2: the world's own answer for the let-down (the owner GoToTask::OpenPieceGo, as HopStep and HoistDownStep ask it): both Sligs
// off the screen and away: go; one at its far end with 5 frames left: not
TEST(BotOpenPiece, TheOwnerHoldsTheLetDownUntilBothAreAway)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 30)});
    {
        const GoToTask::OpenVerdict v = GoToTask::OpenPieceGo(bot, w.mLetDown);
        EXPECT_TRUE(v.mGo) << v.mFrames << " open, certain " << v.mCertain << " beam " << v.mBeam;
    }
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2737, false, 0, 30, 5)});
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mGo);
    // a Slig that faces him on the screen holds it, and the hop way is held where the let-down goes
    BotTestAccess::SetSligs(bot, {MinesSligAt(2587, true, 0, 220), MinesSligAt(2737, false, 0, 30, 59)});
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mGo);
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 30)});
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mHop).mGo);
}

// OpenPiece step 2: with the Sligs away, a moving beam that is due on the landing in the frame he comes down holds the piece, and 40 frames
// later it is clear
TEST(BotOpenPiece, PieceFits_BeamOnTheLanding)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 30)});
    BeamAt beam;
    beam.mX1 = 2480;
    beam.mX2 = 2494;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = 2300;
    beam.mMaxX = 2527;
    beam.mVel256 = -1024;
    world.mBeams.push_back(beam);
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mBeam);
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mGo);
    // (the same beam going the other way from the same place: never on him)
    world.mBeams[0].mX1 = 2400;
    world.mBeams[0].mX2 = 2414;
    world.mBeams[0].mVel256 = 1024;
    world.mBeams[0].mMaxX = 3000;
    EXPECT_TRUE(GoToTask::OpenPieceGo(bot, w.mLetDown).mBeam);
    EXPECT_TRUE(GoToTask::OpenPieceGo(bot, w.mLetDown).mGo);
}

// OpenPiece step 2: the way down is chosen by what fits, not by the walk's cost: the hop off the ledge costs less than the let-down, but has
// more frames in the open to the car, so it is the dear one
TEST(BotOpenPiece, WayDown_ByFitNotCost)
{
    MinesWays w;
    BuildMinesWays(w, true);
    World world;
    world.mEntities.push_back(MineCarAt2287());
    world.mSligs = {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 20)};
    const NavEdge& hop = w.mNav.Edges()[static_cast<std::size_t>(w.mHop[0])];
    const NavEdge& letDown = w.mNav.Edges()[static_cast<std::size_t>(w.mLetDown[0])];
    // (and it is not offered at all: its frames in the open are more than the 101 that the floor's Sligs are ever all away)
    EXPECT_LT(BotTestAccess::AeOpenWayCost(w.mNav, world, hop), 0) << "hop lands at " << w.mNav.Nodes()[static_cast<std::size_t>(hop.mTo)].mX;
    EXPECT_EQ(OpenPiece::MostCertain(PieceSlig(2700, false, 2, 20), kMinesScreen), 2 * OpenPiece::Walk(101, false) + 20 + OpenPiece::kTurn);
    EXPECT_EQ(BotTestAccess::AeOpenWayCost(w.mNav, world, letDown), 0);
    // no Slig on that floor: both as they were
    world.mSligs.clear();
    EXPECT_EQ(BotTestAccess::AeOpenWayCost(w.mNav, world, hop), 0);
}

// OpenPiece step 2: no window ever: the step fails with its reason after kNoWindowSteps, never a blind go
TEST(BotOpenPiece, NoWindow_FailsWithReason)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    // a Slig whose beat never leaves the screen: always on it
    BotTestAccess::SetSligs(bot, {MinesSligAt(2587, true, 2, 30)});
    BotTestAccess::FaceLeft(bot, true);
    std::unique_ptr<Task> task = BotTestAccess::GoToCell(bot, 2312, 720);
    ASSERT_NE(task, nullptr);
    bool failed = false;
    std::string why;
    for (s32 i = 0; i < OpenPiece::kNoWindowSteps + 50 && !failed; i++)
    {
        const TaskStep step = task->Next(bot, "");
        failed = step.mKind == TaskStep::Kind::eFailed;
        if (failed)
        {
            why = step.mWhy;
            EXPECT_NE(step.mFlags & FailFlag::kNoWindow, 0u) << "the failure says it is the Sligs' doing, which the action is not given up for";
        }
        else
        {
            EXPECT_FALSE(step.mKind == TaskStep::Kind::ePrim && (step.mPrim.mBits & static_cast<u32>(Btn::eDown)) != 0) << "a blind go at step " << i;
        }
    }
    EXPECT_TRUE(failed);
    EXPECT_NE(why.find("Sligs never away"), std::string::npos) << why;
}

// OpenPiece (18.1): the beam is asked away only from what he cannot break off: the last frames of the hop down till he stands on the landing, then
// each cell of the walk is its own unit that Bot::BeamHolds stops for. FeeCo's depot: hop 1337,340 -> 1362,460, open 67, no Slig, a beam whose round
// is shorter than the piece: with the whole piece asked clear it never went.
TEST(BotOpenPiece, BeamOnlyOnTheDropNoSlig)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    World& world = BotTestAccess::TheWorld(bot);
    const NavEdge& hop = w.mNav.Edges()[static_cast<std::size_t>(w.mHop[0])];
    const s32 landX = w.mNav.Nodes()[static_cast<std::size_t>(hop.mTo)].mX;
    // a beam sweeping to and fro over the walk back, 60 px short of the landing at its nearest, a round of 80 frames
    BeamAt beam;
    beam.mX1 = landX - 120;
    beam.mX2 = landX - 106;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = landX - 150;
    beam.mMaxX = landX - 70;
    beam.mVel256 = 512;
    world.mBeams.push_back(beam);
    BotTestAccess::SetSligs(bot, {});
    const GoToTask::OpenVerdict v = GoToTask::OpenPieceGo(bot, w.mHop);
    EXPECT_FALSE(v.mBeamNever) << "open " << v.mFrames;
    EXPECT_TRUE(v.mBeam);
    EXPECT_TRUE(v.mGo) << "open " << v.mFrames << " certain " << v.mCertain;
}

// OpenPiece (18.1, as measured in the Mines' 64 states): where a Slig is on the floor the whole piece is asked clear of the beam as before; a stop
// in the open for the beam there was seen and woke the alarm. Mines 5, let down 2312,620 to the car: a beam over the walk cell holds it though the drop
// itself is clear; with no Slig the same beam holds nothing (BeamOnlyOnTheDropNoSlig)
TEST(BotOpenPiece, WithASligTheWholePieceIsAskedClearOfTheBeam)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 30)});
    BeamAt beam;
    beam.mX1 = 2280;
    beam.mX2 = 2294;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = 1500;
    beam.mMaxX = 3000;
    beam.mVel256 = -1024;
    beam.mPause = 78;
    world.mBeams.push_back(beam);
    const GoToTask::OpenVerdict held = GoToTask::OpenPieceGo(bot, w.mLetDown);
    EXPECT_FALSE(held.mBeam);
    EXPECT_FALSE(held.mGo);
    BotTestAccess::SetSligs(bot, {});
    EXPECT_TRUE(GoToTask::OpenPieceGo(bot, w.mLetDown).mBeam);
}

// OpenPiece (18.2): a Slig whose beat has an end on the screen is back on it as soon as it has turned: no certain window can ever come, known from
// its beat at the first call, not after 4,000 frames. Barracks 1: beat 1662..1912 on a screen that ends at 1875.
TEST(BotOpenPiece, NeverByBeatIsKnownAtOnce)
{
    const OpenPiece::Screen barracks = {1500, 1875};
    OpenPiece::Slig full;
    full.mX = 1700;
    full.mLeftEnd = 1662;
    full.mRightEnd = 1912;
    full.mPauseLeft = 30;
    full.mPauseRight = 30;
    EXPECT_LT(OpenPiece::MostCertain(full, barracks), 67 + OpenPiece::kMargin);
    // a half size one: 9 frames out and 9 back by the edge, with the real most pause it is 72, short of the 77 the piece needs
    OpenPiece::Slig half = full;
    half.mHalf = true;
    half.mPauseLeft = 25;
    half.mPauseRight = 25;
    half.mPauseLeftMax = 54;
    half.mPauseRightMax = 54;
    EXPECT_EQ(OpenPiece::MostCertain(half, barracks), 72);
    // a beat well beyond the screen has room
    OpenPiece::Slig far = full;
    far.mLeftEnd = 1900;
    far.mRightEnd = 2600;
    EXPECT_GE(OpenPiece::MostCertain(far, barracks), 67 + OpenPiece::kMargin);
    // and the owner says it at the first call
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    SligAt s = MinesSligAt(2587, true, 2, 30);
    s.mBeatMin = 2300;
    s.mBeatMax = 2700;
    BotTestAccess::SetSligs(bot, {s});
    const GoToTask::OpenVerdict v = GoToTask::OpenPieceGo(bot, w.mLetDown);
    EXPECT_TRUE(v.mNever) << "most " << v.mMost << " open " << v.mFrames;
    BotTestAccess::SetSligs(bot, {});
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mNever);
}

// OpenPiece (18.2): where no certain window can exist the older rule of the step decides (the let-down's quiet and its 3,000 frames), the
// piece is not held 4,000 frames and failed
TEST(BotOpenPiece, NeverFallsToTheOlderRule)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    SligAt s = MinesSligAt(2587, true, 2, 30);
    s.mBeatMin = 2300;
    s.mBeatMax = 2700;
    BotTestAccess::SetSligs(bot, {s});
    BotTestAccess::FaceLeft(bot, true);
    std::unique_ptr<Task> task = BotTestAccess::GoToCell(bot, 2312, 720);
    ASSERT_NE(task, nullptr);
    bool down = false;
    for (s32 i = 0; i < 2500 && !down; i++)
    {
        const TaskStep step = task->Next(bot, "");
        ASSERT_NE(step.mKind, TaskStep::Kind::eFailed) << step.mWhy << " at step " << i;
        down = step.mKind == TaskStep::Kind::ePrim && (step.mPrim.mBits & static_cast<u32>(Btn::eDown)) != 0;
    }
    EXPECT_TRUE(down) << "the older rule lets him down after its own count";
}

// OpenPiece (18.3): a piece whose beam is never away from a unit of it long enough (known from the beam's clock at once) fails the step with kNoWindow
// and marks its edge with the world it was found in; the planner reads the mark and the step is not failed again, the older rule decides; the mark
// goes when the world changes in a typed way (a Slig awake, a switch, an item in hand, he stands elsewhere), not by time
TEST(BotPlan, NoWindowEdgeNotOfferedAgainAtOnce)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {});
    // a beam that is over the landing for ever (its carrier drifts four pixels a frame either way from there)
    BeamAt beam;
    beam.mX1 = 2300;
    beam.mX2 = 2314;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = 2300;
    beam.mMaxX = 2330;
    beam.mDrift256 = 1024;
    world.mBeams.push_back(beam);
    BotTestAccess::FaceLeft(bot, true);
    const NavEdge& edge = w.mNav.Edges()[static_cast<std::size_t>(w.mLetDown[0])];
    EXPECT_FALSE(bot.NoWindowMarked(edge));
    // known at once from the beam's clock, not after 4,000 frames
    const GoToTask::OpenVerdict v = GoToTask::OpenPieceGo(bot, w.mLetDown);
    EXPECT_TRUE(v.mBeamNever);
    EXPECT_TRUE(v.mNever);
    bot.MarkNoWindow(edge);
    EXPECT_TRUE(bot.NoWindowMarked(edge)) << "the edge is marked at once";
    // the same world, however long after (no clock): still closed
    for (s32 i = 0; i < 10; i++)
    {
        BotTestAccess::Put(bot, 2312, 620);
    }
    EXPECT_TRUE(bot.NoWindowMarked(edge));
    // a switch changed, an item in hand, he stands elsewhere, a Slig awake: each opens it
    world.mSwitches[7] = 1;
    EXPECT_FALSE(bot.NoWindowMarked(edge));
    world.mSwitches[7] = 0;
    EXPECT_TRUE(bot.NoWindowMarked(edge));
    world.mRocks = 1;
    EXPECT_FALSE(bot.NoWindowMarked(edge));
    world.mRocks = 0;
    BotTestAccess::Put(bot, 2362, 620);
    EXPECT_FALSE(bot.NoWindowMarked(edge));
    BotTestAccess::Put(bot, 2312, 620);
    EXPECT_TRUE(bot.NoWindowMarked(edge));
    BotTestAccess::SetSligs(bot, {MinesSligAt(2587, true, 2, 30)});
    EXPECT_FALSE(bot.NoWindowMarked(edge));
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
        const s32 to = NodeNear(nav, 262, 100);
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

// AO: a Slig TLV marked made with no Slig of it about is spent (its Slig died and its destructor marked the TLV next to it:
// RuptureFarms return's path 16, #2001 by #2000); made with its Slig about, or not made, it is not
// A Slig taken over doesn't go after a Slig past a wall on its floor: it would walk into the wall holding the way to it
// till its time ran out (RuptureFarms return path 16: Slig#2001 at 2538 held right for 1000 frames at its screen's wall)
TEST(BotAoSaves, ATakenOverSligShootsNoSligPastAWall)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 2000, 100, 0));
    in.mLines.push_back(Line(1000, 0, 1000, 100, 1));
    NavGraph g;
    g.Build(in);
    World world;
    SligAt me;
    me.mX = 500;
    me.mY = 100;
    me.mPossessed = true;
    world.mSligs.push_back(me);
    SligAt other;
    other.mX = 1500;
    other.mY = 100;
    world.mSligs.push_back(other);
    s32 x = 0;
    // (with no nav, as before: the wall isn't known)
    EXPECT_TRUE(ClearSligTask::Target(world, me, nullptr, x));
    EXPECT_FALSE(ClearSligTask::Target(world, me, nullptr, x, true, &g));
    // On its side of the wall it is shot
    world.mSligs[1].mX = 900;
    ASSERT_TRUE(ClearSligTask::Target(world, me, nullptr, x, true, &g));
    EXPECT_EQ(x, 900);
}

TEST(BotAoSaves, ASligTlvLeftMadeWithNoSligAboutIsSpent)
{
    EXPECT_TRUE(GameView::AoSligTlvSpent(true, true, false));
    EXPECT_FALSE(GameView::AoSligTlvSpent(true, true, true));
    EXPECT_FALSE(GameView::AoSligTlvSpent(false, false, false));
    EXPECT_FALSE(GameView::AoSligTlvSpent(false, true, false));
}

// AO: a ring errand given up (no way to the ring and back) is not planned again from the path it was set out from while
// nothing there has changed (Scrabania's path 4 to path 6 and back, six times: STUCK "back and forth between paths")
TEST(BotAoSaves, ARingErrandGivenUpIsNotPlannedAgainWithNothingChanged)
{
    std::map<s32, u64> givenUp;
    const s32 key = ::Bot::BotMemory::RingErrandKey(9, 4, 6);
    EXPECT_FALSE(::Bot::BotMemory::RingErrandSpent(givenUp, key, 77));
    givenUp[key] = 77;
    EXPECT_TRUE(::Bot::BotMemory::RingErrandSpent(givenUp, key, 77));
    // something changed there: planned again
    EXPECT_FALSE(::Bot::BotMemory::RingErrandSpent(givenUp, key, 78));
    // nor another errand: another path for the ring, or from another path
    EXPECT_FALSE(::Bot::BotMemory::RingErrandSpent(givenUp, ::Bot::BotMemory::RingErrandKey(9, 4, 7), 77));
    EXPECT_FALSE(::Bot::BotMemory::RingErrandSpent(givenUp, ::Bot::BotMemory::RingErrandKey(9, 5, 6), 77));
}

// AO: a ring is fetched from the next path only where its giver stands on the screen he comes in on from this path (the
// Rupture Farms return's path 18 for path 16, the giver by the way in), not one two wells and a hop off (Scrabania's path 6
// for path 4)
TEST(BotAoSaves, ARingIsFetchedFromTheNextPathOnlyWithItsGiverByTheWayIn)
{
    PathSummary dest;
    dest.mRingGivers = 1;
    dest.mRingGiverScreens.insert(5 + 1000 * 1);
    dest.mExitScreens[4].insert(0 + 1000 * 2);
    dest.mExitScreens[7].insert(5 + 1000 * 1);
    EXPECT_FALSE(dest.RingByTheWayIn(4));
    EXPECT_TRUE(dest.RingByTheWayIn(7));
    EXPECT_FALSE(dest.RingByTheWayIn(9));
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

// AO, saving them: stuck with no plan in the path where he ran from a Slog to a ledge (the Rupture Farms return's path 15 with no
// grenade: the Slig taken over there spent, the Sligs of 5560 alive, he was shut in west of them): that run is not taken again there
TEST(BotAoSaves, StuckWithNoPlanAfterARunFromASlogMakesTheRunADeadEnd)
{
    const std::pair<s32, s32> runIn{2015, 812};
    const StuckWhy noPlan = StuckWhy::eNoPlan;
    EXPECT_TRUE(BotTestAccess::RunInDeadEnd(false, true, 2015, runIn, noPlan));
    // (not in another path, not with none taken, not stuck for another reason, not in AE or out of save_all)
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(false, true, 2016, runIn, noPlan));
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(false, true, 2015, {-1, 0}, noPlan));
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(false, true, 2015, runIn, StuckWhy::eOther));
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(true, true, 2015, runIn, noPlan));
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(false, false, 2015, runIn, noPlan));
}

// AO, saving them: stuck with no plan down where a timed trap door let him in (RuptureFarms' path 15, the ledge of 694 under the
// door of ring #6000, the Slig below awake): that door is a dead end, not gone through again in this path
TEST(BotAoSaves, StuckWithNoPlanUnderATimedTrapDoorMakesItADeadEnd)
{
    EXPECT_EQ(BotTestAccess::TimedPullThing("Use #6000 and through at once"), "#6000");
    EXPECT_EQ(BotTestAccess::TimedPullThing("Use #6000"), "");
    const std::tuple<s32, std::string, s32> through{2015, "#6000", 694};
    const StuckWhy noPlan = StuckWhy::eNoPlan;
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 694, noPlan));
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 794, noPlan));
    // (not back up above where he came down, not in another path, not stuck for another reason, not in AE or out of save_all)
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 316, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2016, through, 694, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 694, StuckWhy::eOther));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(true, true, 2015, through, 694, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, false, 2015, through, 694, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, {-1, std::string(), 0}, 694, noPlan));
}

// AO, saving them: stuck with no plan lower than where a timed trap door let him down, but seen back up above it since: he got
// out of there, and what he is stuck in is not that door's dead end. The Rupture Farms return's path 15, seed 2: through ring
// #6000's door to 8757,694 at f=17403, #14000 rescued, up at 7758,312 at f=19624, stuck at 1564,797 at f=32287: the ring was
// ruled out and #14000 written off after the rewind to the path's start.
TEST(BotAoSaves, StuckAfterComingBackUpFromUnderATimedTrapDoorIsNotItsDeadEnd)
{
    const std::tuple<s32, std::string, s32> through{2015, "#6000", 694};
    const StuckWhy noPlan = StuckWhy::eNoPlan;
    // (down there he has not left: on the ledge, and on the floors under it)
    s32 leftAt = BotTestAccess::TimedThroughLeftAt(2015, through, 694, 17403, -1);
    EXPECT_EQ(leftAt, -1);
    leftAt = BotTestAccess::TimedThroughLeftAt(2015, through, 1273, 19187, leftAt);
    EXPECT_EQ(leftAt, -1);
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 797, noPlan, leftAt, 19200));
    // (seen up above it: left then, and no later sighting moves it on)
    leftAt = BotTestAccess::TimedThroughLeftAt(2015, through, 312, 19624, leftAt);
    EXPECT_EQ(leftAt, 19624);
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2015, through, 213, 20557, leftAt), 19624);
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2015, through, 797, 32287, leftAt), 19624);
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 797, noPlan, leftAt, 32287));
    // (a rewind to before he left has him down there again: the dead end is the door's until that frame comes round)
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(false, true, 2015, through, 794, noPlan, leftAt, 18021));
    // (and leaving earlier on the new try is taken from then)
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2015, through, 312, 18900, leftAt), 18900);
    // (another path's door, or none, is not left by being high up here)
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2016, through, 312, 19624, -1), -1);
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2015, {-1, std::string(), 0}, 312, 19624, -1), -1);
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
TEST(BotDomain, AnAoLeversSpawnerSligThatWalksOffItsScreenIsChantedAtFromALedgeItWalksUnder)
{
    // AO: the lever's spawner lets its Slig down onto the floor, and it walks the floor off its screen. Chanted at from the
    // lever it walked off as the chant took; from the ledge of the next screen it walks under it was his. The Rupture Farms
    // return's path 7: the lever of 74, Slig#9008 off the lift and along 1274, the ledge of 1464,1173: "Run back to the right
    // and jump to the ledge where you can chant and possess the Slig".
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 1274, 1700, 1274, 0));
    in.mLines.push_back(Line(1450, 1173, 1650, 1173, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 1462, 1173, 1486, 1270));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 9004, 290, 1250, 340, 1274));
    world.mEntities.back().mSwitch = 74;
    Entity spawner = MakeEntity(EntityKind::eSlig, 9008, 425, 1054, 449, 1078);
    spawner.mSwitch = 74;
    world.mEntities.push_back(spawner);
    s32 side = 0;
    const s32 ledge = Domain::SpawnWalkOffCell(g, world, world.mEntities[0], world.mEntities[1], &side);
    ASSERT_GE(ledge, 0);
    EXPECT_EQ(g.Nodes()[ledge].mY, 1173);
    EXPECT_EQ(g.CameraOf(g.Nodes()[ledge].mX, 1168), g.CameraOf(1500, 1168));
    EXPECT_EQ(side, 1);
    // (not one that starts out after him: it comes down shooting, SpawnLandsOn's)
    world.mEntities[1].mInputs[0] = 1;
    EXPECT_LT(Domain::SpawnWalkOffCell(g, world, world.mEntities[0], world.mEntities[1], &side), 0);
    world.mEntities[1].mInputs[0] = 0;
    // (nor to a screen another Slig is awake on)
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 8003, 1527, 1250, 1551, 1274));
    EXPECT_LT(Domain::SpawnWalkOffCell(g, world, world.mEntities[0], world.mEntities[1], &side), 0);
    world.mEntities.back().mGone = true;
    EXPECT_GE(Domain::SpawnWalkOffCell(g, world, world.mEntities[0], world.mEntities[1], &side), 0);
}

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

// AO, saving them: a Mudokon a cell from a mine is led out of the reach of its blast and told to wait before it is blown up
// (the Rupture Farms return's path 16, #6002 by Mine#6022: "Have the Mudokon follow you to the left and tell him to wait")
TEST(BotDomain, AMudokonByAMineIsLedOutOfItsBlastBeforeItIsBlownUpInAoSaveAll)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 100, 1000, 100, 0));
    NavFeature mine = Feature(FeatureKind::eHazard, 600, 80, 624, 104);
    mine.mSwitch = World::HazardSwitch(20);
    in.mFeatures.push_back(mine);
    NavGraph g;
    g.Build(in);
    World world;
    Entity m = MakeEntity(EntityKind::eMine, 20, 600, 80, 624, 104);
    m.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(m);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 9, 563, 60, 587, 100));
    world.mRocks = 2;
    const Goap::Fact blown{Key::Switch(World::HazardSwitch(20)), 1};
    const Domain d = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr, false, true);
    const Goap::Action* aside = nullptr;
    for (const Goap::Action& a : d.mActions)
    {
        if (d.mSteps[a.mTag].mKind == StepKind::eMudAside)
        {
            aside = &a;
        }
        if (d.mSteps[a.mTag].mKind == StepKind::eBlow)
        {
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Aside(9), 1}), a.mPre.end()) << a.mName;
        }
    }
    ASSERT_NE(aside, nullptr) << d.Text();
    // (led to a cell out of the blast's reach with a margin, on its side of the mine)
    const NavNode& stage = g.Nodes()[d.mSteps[aside->mTag].mEdge];
    EXPECT_FALSE(Domain::InBlast(612, 104, stage.mX, stage.mY, false, 75)) << stage.mX;
    EXPECT_LT(stage.mX, 600);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {blown}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << d.Text();
    bool asideFirst = false;
    for (const s32 k : plan.mSteps)
    {
        const StepKind kind = d.mSteps[d.mActions[k].mTag].mKind;
        asideFirst = asideFirst || kind == StepKind::eMudAside;
        if (kind == StepKind::eBlow)
        {
            break;
        }
    }
    EXPECT_TRUE(asideFirst);

    // A Mudokon out of the blast's reach is no matter
    world.mEntities.back() = MakeEntity(EntityKind::eMudokon, 9, 263, 60, 287, 100);
    const Domain far = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr, false, true);
    for (const Goap::Action& a : far.mActions)
    {
        EXPECT_NE(far.mSteps[a.mTag].mKind, StepKind::eMudAside) << a.mName;
    }
}

// AO: any chant lets a held ring go (Abe::Motion_150_Chant), so the plain chants (a rescue, a take-over) use it up; and a ring
// is brought only into a path with mines and no giver of its own
TEST(BotDomain, AChantUsesUpAHeldRingInAo)
{
    Domain d;
    d.mStart.Set(Key::kRing, 1);
    const auto action = [&d](const std::string& name, StepKind kind, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects)
    {
        DomainStep step;
        step.mKind = kind;
        Goap::Action a;
        a.mName = name;
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mCost = 100;
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(a);
    };
    action("Take over Slig#7 and burst it from 100,100", StepKind::eBurstSlig, {{Key::Mud(7), 0}}, {{Key::Mud(7), 2}});
    action("Blow up the bombs of screen 5 with the ring from 200,100", StepKind::eRingBlast, {{Key::kRing, 1}}, {{Key::kRing, 0}, {Key::Switch(20), 1}});
    action("Use Lever#3 sw9 on", StepKind::eUse, {}, {{Key::Switch(9), 1}});
    Domain::ChantsSpendRing(d);
    EXPECT_NE(std::find(d.mActions[0].mEffects.begin(), d.mActions[0].mEffects.end(), Goap::Fact{Key::kRing, 0}), d.mActions[0].mEffects.end());
    EXPECT_EQ(d.mActions[2].mEffects.size(), 1u);
    // (a plan that lets the ring go on the take-over, blowing nothing up, ranks after any that doesn't)
    const Goap::Plan burst = Goap::Planner::Find(d.mStart, {{Key::Mud(7), 2}}, d.mActions);
    ASSERT_TRUE(burst.mFound) << burst.mMiss;
    EXPECT_TRUE(::Bot::Bot::PlanWastesRing(burst, d.mActions, d));
    const Goap::Plan blast = Goap::Planner::Find(d.mStart, {{Key::Switch(20), 1}, {Key::Mud(7), 2}}, d.mActions);
    ASSERT_TRUE(blast.mFound) << blast.mMiss;
    EXPECT_FALSE(::Bot::Bot::PlanWastesRing(blast, d.mActions, d));
    const Goap::Plan lever = Goap::Planner::Find(d.mStart, {{Key::Switch(9), 1}}, d.mActions);
    EXPECT_FALSE(::Bot::Bot::PlanWastesRing(lever, d.mActions, d));
    PathSummary next;
    EXPECT_FALSE(next.WantsRingBrought());
    next.mMines = 2;
    EXPECT_TRUE(next.WantsRingBrought());
    next.mRingGivers = 1;
    EXPECT_FALSE(next.WantsRingBrought());
}

// AO, saving them: run into an open trap door, he goes on at his run's pace as he falls (NavGraph::RunIntoTrap). The Rupture Farms
// return's path 15, the door of ring #6000 at 7619..7643,316: run at, he came down at 7708 on the ledge of 695 by the boom
// machine (measured, r15/auto/td3); walked off into it, or stood on it as it opens, he drops straight down to 793.
TEST(BotAoSaves, ARunIntoAnOpenTrapDoorComesDownFurtherOn)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(7287, 316, 7618, 316, 0));
    in.mLines.push_back(Line(7644, 316, 7927, 316, 0));
    in.mLines.push_back(Line(7640, 695, 7672, 695, 0));
    in.mLines.push_back(Line(7698, 695, 7899, 695, 0));
    in.mLines.push_back(Line(7546, 793, 7920, 793, 0));
    in.mLines.push_back(Line(7314, 793, 7519, 793, 0));
    in.mLines.push_back(Line(7646, 576, 7646, 705, 1));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 7619, 316, 7643, 340);
    trap.mSwitch = 5;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 beside = g.NodeAt(7608, 316, false, 12);
    const s32 back = g.NodeAt(7508, 316, false, 12);
    const s32 ledge = g.NodeAt(7708, 695, false, 12);
    const s32 floor = g.NodeAt(7633, 793, false, 12);
    ASSERT_GE(beside, 0);
    ASSERT_GE(back, 0);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(floor, 0);
    const auto runIn = [&g](s32 from, s32 to)
    {
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == from && e.mTo == to && e.mKind == EdgeKind::eFall && e.mRunIn)
            {
                return &e;
            }
        }
        return static_cast<const NavEdge*>(nullptr);
    };
    // (from beside it and from four cells back, wanting it open as the walk into it does)
    const NavEdge* run = runIn(beside, ledge);
    ASSERT_NE(run, nullptr);
    EXPECT_NE(runIn(back, ledge), nullptr);
    EXPECT_EQ(runIn(g.NodeAt(7383, 316, false, 12), ledge), nullptr);
    s32 sw = 0;
    s32 value = -1;
    ASSERT_TRUE(g.Condition(*run, &sw, &value));
    EXPECT_EQ(sw, 5);
    EXPECT_EQ(value, 1);
    EXPECT_TRUE(HasEdge(g, beside, floor, EdgeKind::eFall));
    // (and from the right: down on the end of the floor of 7314..7519,793, measured at 7508)
    EXPECT_NE(runIn(g.NodeAt(7658, 316, false, 12), g.NodeAt(7508, 793, false, 12)), nullptr);
    // Not in a run that doesn't save them
    in.mSaves = false;
    NavGraph plain;
    plain.Build(in);
    for (const NavEdge& e : plain.Edges())
    {
        EXPECT_FALSE(e.mRunIn);
    }
}

TEST(BotAoSaves, ASligThatSparesATakenOverOneIsShotByItWithAMudokonBetween)
{
    // (taken over at all: in the game's path 15 the plan has "Take over Slig#13008 from 7708,695 and shoot Slig#13012 with it")
    const std::vector<std::string> spared = SparingPairActions(60, true);
    EXPECT_FALSE(spared.empty());
    // (one that fires at once, delay 0, does fire at it: refused for the Mudokon, as before; and none out of save_all)
    EXPECT_TRUE(SparingPairActions(0, true).empty()) << ::testing::PrintToString(SparingPairActions(0, true));
    EXPECT_EQ(SparingPairActions(60, false), SparingPairActions(0, false));
    // (facing each other: the chant panics them, and a panicking one shoots the one taken over, Slig::Brain_PanicRunning)
    EXPECT_TRUE(SparingPairActions(60, true, false).empty());
}

// The same pair not seen yet (from the floor above the trap door that drops him onto their screen): as the map has them face.
// Refused as a pair, neither Mudokon under them could be had from the way in, and he never went down.
TEST(BotAoSaves, ASparingPairNotSeenYetIsPlannedAsTheMapHasThemFace)
{
    EXPECT_FALSE(SparingPairActions(60, true, true, false).empty());
    EXPECT_TRUE(SparingPairActions(60, true, false, false).empty());
    EXPECT_TRUE(SparingPairActions(0, true, true, false).empty());
    // (a guess: it costs more than one of a pair seen so, for any other way there to go first. RuptureFarms' path 16, the pair
    // of 7011 and 7012 by #7006: taken over so from off their screen in place of the drop of #7011 through the trap door)
    std::vector<s32> guessed;
    std::vector<s32> seen;
    SparingPairActions(60, true, true, false, &guessed);
    SparingPairActions(60, true, true, true, &seen);
    ASSERT_FALSE(guessed.empty());
    ASSERT_FALSE(seen.empty());
    EXPECT_GE(*std::min_element(guessed.begin(), guessed.end()), *std::min_element(seen.begin(), seen.end()) + 3000);
    // (and only from their screen or one next to it: from two screens off, none; one screen off, as on theirs. RuptureFarms'
    // path 16, the pair of 7011 and 7012 planned so from four screens off)
    EXPECT_TRUE(SparingPairActions(60, true, true, false, nullptr, 2515).empty());
    EXPECT_FALSE(SparingPairActions(60, true, true, false, nullptr, 1265).empty());
    EXPECT_FALSE(SparingPairActions(60, true, true, true, nullptr, 2515).empty());
}

// AO save_all: not chanted for from a floor a Slig a spawner made is about on, awake, on that screen (its entity the spawner's).
// The Rupture Farms return's path 15, the one left of the four the zone of 60 drops onto the floor of 1175: it shot him there
// twenty times over, chanting for #18022.
TEST(BotAoSaves, NoChantForAMudokonFromAFloorASpawnedSligIsAbout)
{
    const auto chants = [](bool slig, bool spawner)
    {
        NavInput in;
        in.mIsAe = false;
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
        Entity made = MakeEntity(EntityKind::eSlig, 1020, 300, 170, 324, 200);
        made.mSwitch = spawner ? 60 : 0;
        made.mGone = true;
        world.mEntities.push_back(made);
        if (slig)
        {
            SligAt at;
            at.mX = 312;
            at.mY = 200;
            at.mId = 1020;
            world.mSligs.push_back(at);
        }
        const s32 abe = g.NodeAt(262, 200, false);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#1007") == 0 && a.mName.find(" by a chant from ") != std::string::npos)
            {
                return true;
            }
        }
        return false;
    };
    EXPECT_TRUE(chants(false, true));
    EXPECT_FALSE(chants(true, true));
}

// AO, the Rupture Farms return's path 4: the Slig of 2638 shot at him as he ran past it, the claw on its screen let out the
// alarm of 41, and back onto that screen from the next one while it was on, the three Slig spawners of 41 made their Sligs as
// he came (one behind him) and he was shot. The way back is held on the last cell before that screen till the alarm ends.
TEST(BotGoTo, AoAlarmEntry_HeldOffTheScreenOfSpawnersAClawsAlarmIsLettingOut)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 315, 3000, 315, 0));
    NavGraph g;
    g.Build(in);
    relive::Path_SecurityClaw claw;
    claw.mAlarmSwitchId = 41;
    claw.mAlarmDuration = 150;
    relive::Path_TLV none;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 1, 1500, 170, 1524, 194));
    world.mTlvs.push_back(&claw);
    Entity spawner = MakeEntity(EntityKind::eSlig, 2, 1596, 291, 1620, 315);
    spawner.mSwitch = 41;
    world.mEntities.push_back(spawner);
    world.mTlvs.push_back(&none);
    const s32 from = g.NodeAt(2338, 315, false);
    const s32 to = g.NodeAt(1314, 315, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(from, to, nullptr, path));
    const s32 cam = g.CameraOf(1400, 310);
    // (the alarm off: nothing to wait for)
    EXPECT_EQ(Domain::AlarmLetsOut(g, world, cam), 0);
    EXPECT_EQ(GoToTask::AlarmEntry(g, world, from, path), -1);
    // (on: the step onto that screen is the one held, and the wait is the alarm's pause and length)
    world.mSwitches[41] = 1;
    s32 frames = 0;
    EXPECT_EQ(Domain::AlarmLetsOut(g, world, cam, &frames), 41);
    EXPECT_EQ(frames, 180);
    const s32 k = GoToTask::AlarmEntry(g, world, from, path);
    ASSERT_GE(k, 0);
    const NavEdge& in1 = g.Edges()[path[static_cast<std::size_t>(k)]];
    EXPECT_NE(g.CameraOf(g.Nodes()[in1.mFrom].mX, 310), cam);
    EXPECT_EQ(g.CameraOf(g.Nodes()[in1.mTo].mX, 310), cam);
    // (a spawner whose Slig is dead is spent; a claw that is gone lets out nothing; and on that screen already, nothing held)
    World spent = world;
    spent.mEntities[1].mGone = true;
    EXPECT_EQ(GoToTask::AlarmEntry(g, spent, from, path), -1);
    World noClaw = world;
    noClaw.mEntities[0].mGone = true;
    EXPECT_EQ(GoToTask::AlarmEntry(g, noClaw, from, path), -1);
    std::vector<s32> back;
    ASSERT_TRUE(g.FindPath(to, g.NodeAt(1614, 315, false), nullptr, back));
    EXPECT_EQ(GoToTask::AlarmEntry(g, world, to, back), -1);
    // (AE: its claws are not AO's)
    in.mIsAe = true;
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(Domain::AlarmLetsOut(ae, world, cam), 0);
}

// AO, the Rupture Farms return's path 4: "Quickly roll into the tube and arm the bomb and roll back out. The Slig will wake up
// but only in time to die and not shoot you." A roll is a noise (Abe::Motion_25_RollLoop): rolled through the tube by the Slig
// asleep at 3612 on the way past it, it woke and shot him, 142 times. A roll that ends in a sleeper's waking reach wakes it
// (SleeperWokenLanding), so the tube is a region of its own, and the timed mine is armed from the cell it is rolled in from.
TEST(BotSligs, AoARollInASleepingSligsReachWakesItAndTheTimedMineIsArmedFromOutside)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 315, 1000, 315, 0));
    // (a tube: a ceiling 40 over the floor, walls down to it at both ends)
    in.mLines.push_back(Line(410, 275, 505, 275, 3));
    in.mLines.push_back(Line(410, 0, 410, 275, 2));
    in.mLines.push_back(Line(505, 0, 505, 275, 1));
    NavGraph g;
    g.Build(in);
    relive::Path_TLV none;
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 1, 563, 291, 587, 315);
    slig.mState = 1;
    slig.mInputs[2] = 6;
    world.mEntities.push_back(slig);
    world.mTlvs.push_back(&none);
    Entity mine = MakeEntity(EntityKind::eTimedMine, 2, 528, 305, 548, 315);
    mine.mInputs[0] = 30;
    world.mEntities.push_back(mine);
    world.mTlvs.push_back(&none);
    s32 rollIn = -1;
    s32 walkFar = -1;
    for (std::size_t k = 0; k < g.Edges().size(); k++)
    {
        const NavEdge& e = g.Edges()[k];
        const NavNode& to = g.Nodes()[e.mTo];
        rollIn = rollIn < 0 && e.mKind == EdgeKind::eRoll && !e.mLeft && to.mX >= 440 && to.mX <= 500 ? static_cast<s32>(k) : rollIn;
        walkFar = walkFar < 0 && e.mKind == EdgeKind::eWalk && to.mX < 380 ? static_cast<s32>(k) : walkFar;
    }
    ASSERT_GE(rollIn, 0);
    ASSERT_GE(walkFar, 0);
    EXPECT_EQ(Domain::SleeperWokenLanding(g, world, g.Edges()[rollIn]), 1);
    EXPECT_EQ(Domain::SleeperWokenLanding(g, world, g.Edges()[walkFar]), 0);
    s32 arm = -1;
    s32 retreat = -1;
    ASSERT_EQ(Domain::TimedMineFor(g, world, world.mEntities[0], &arm, &retreat), &world.mEntities[1]);
    const Domain d = Domain::Build(g, world, g.NodeAt(290, 315, false), nullptr, false, true);
    EXPECT_NE(d.mRegions[arm], d.mRegions[retreat]);
    const Goap::Action* armIt = nullptr;
    for (const Goap::Action& a : d.mActions)
    {
        armIt = a.mName.rfind("Arm TimedMine#2 ", 0) == 0 ? &a : armIt;
    }
    ASSERT_NE(armIt, nullptr) << d.Text();
    EXPECT_TRUE(HasFact(armIt->mPre, Key::kRegion, d.mRegions[retreat] + 1));
    EXPECT_TRUE(HasFact(armIt->mEffects, Key::Mud(1), 2));
    // (AE: none of it)
    in.mIsAe = true;
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(Domain::SleeperWokenLanding(ae, world, g.Edges()[rollIn]), 0);
}

// AO, Rupture Farms' path 15, Secret Area A: down off his ledge to 1464,1278 by the Slig asleep at 1589,1173 on the ledge beside
// it, the landing woke it (SleeperWokenLanding), it walked off its own ledge after him and shot him. Woken where it can walk
// to where he lands, it has to be dead first; woken where it can't come (asleep on a floor below), the way is there dearly.
TEST(BotSligs, AoADropWhereTheSligItWakesCanWalkAfterHimNeedsItDeadFirst)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1100, 1278, 1700, 1278, 0));
    in.mLines.push_back(Line(1378, 1173, 1475, 1173, 0));
    in.mLines.push_back(Line(1530, 1173, 1640, 1173, 0));
    NavGraph g;
    g.Build(in);
    relive::Path_TLV none;
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 1, 1577, 1149, 1601, 1173);
    slig.mState = 1;
    slig.mInputs[2] = 12; // (every way down off the west ledge in its reach: the domain keeps one crossing per pair of regions)
    world.mEntities.push_back(slig);
    world.mTlvs.push_back(&none);
    std::vector<s32> woken;
    for (std::size_t k = 0; k < g.Edges().size(); k++)
    {
        const NavEdge& e = g.Edges()[k];
        const NavNode& from = g.Nodes()[e.mFrom];
        const NavNode& to = g.Nodes()[e.mTo];
        if (from.mY < 1200 && from.mX < 1480 && to.mY > 1250 && Domain::SleeperWokenLanding(g, world, e) == 1)
        {
            woken.push_back(static_cast<s32>(k));
        }
    }
    std::string edges;
    for (const NavEdge& e : g.Edges())
    {
        edges += g.Nodes()[e.mFrom].mY < 1200 && g.Nodes()[e.mTo].mY > 1250 ? " " + g.EdgeName(e) + " " + std::to_string(g.Nodes()[e.mFrom].mX) + "->" + std::to_string(g.Nodes()[e.mTo].mX) + "=" + std::to_string(Domain::SleeperWokenLanding(g, world, e)) : "";
    }
    ASSERT_FALSE(woken.empty()) << edges;
    EXPECT_TRUE(Domain::WokenSligComesTo(g, world, 1, g.Edges()[woken[0]].mTo));
    const Domain d = Domain::Build(g, world, g.NodeAt(1389, 1173, false), nullptr, false, true);
    s32 crossings = 0;
    for (const s32 k : woken)
    {
        const NavEdge& e = g.Edges()[k];
        const std::string name = "Cross " + g.EdgeName(e) + " " + std::to_string(g.Nodes()[e.mFrom].mX) + "," + std::to_string(g.Nodes()[e.mFrom].mY) + "->" +
                                 std::to_string(g.Nodes()[e.mTo].mX) + "," + std::to_string(g.Nodes()[e.mTo].mY);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName == name)
            {
                crossings++;
                EXPECT_TRUE(HasFact(a.mPre, Key::Mud(1), 2)) << name;
            }
        }
    }
    EXPECT_GT(crossings, 0) << edges << "\n" << d.Text();

    // (asleep on the floor below instead: woken, it can't climb up to the ledge he lands on, and the way is there with it alive)
    World below;
    Entity low = MakeEntity(EntityKind::eSlig, 1, 1577, 1254, 1601, 1278);
    low.mState = 1;
    low.mInputs[2] = 5;
    below.mEntities.push_back(low);
    below.mTlvs.push_back(&none);
    const s32 ledge = g.NodeAt(1564, 1173, false);
    ASSERT_GE(ledge, 0);
    EXPECT_FALSE(Domain::WokenSligComesTo(g, below, 1, ledge));
    // (nor on its own floor: beside him there, the way's other rules see to it)
    EXPECT_FALSE(Domain::WokenSligComesTo(g, below, 1, g.NodeAt(1200, 1278, false)));
    // (AE: none of it)
    in.mIsAe = true;
    NavGraph ae;
    ae.Build(in);
    EXPECT_FALSE(Domain::WokenSligComesTo(ae, world, 1, g.Edges()[woken[0]].mTo));
}

// Rupture Farms' path 15, Secret Area A: crouched at 1339,797 to roll under the saw of 1347..1373 on the way to #15016 at 1489,
// RecruitTask stood him up again each time (the Mudokon within 250), and he crouched and stood every 23 frames for 4,000.
TEST(BotTasks, RecruitStaysDownWhileItsWayRollsUnderADrill)
{
    EXPECT_TRUE(RecruitTask::StandsUpByMud(true, true, true, false, false, false));
    EXPECT_FALSE(RecruitTask::StandsUpByMud(true, true, true, false, false, true));
    EXPECT_FALSE(RecruitTask::StandsUpByMud(false, false, false, false, false, false));
    EXPECT_FALSE(RecruitTask::StandsUpByMud(true, true, false, false, false, false));
}

// AO, saving them, Rupture Farms' path 15, Secret Area A: the way from 1339 goes a cell under the fast saw of 1347..1373 to 1364 and
// hops on from there over the gap, by the saw of 1447..1473, never both out of the way at once. The roll goes on along the floor
// out from under the first (GoToTask::RollOutPast) to 1389 and stops; the rest is timed from there on its own.
TEST(BotSweep, AoARollUnderOneDrillAloneWhenTheWayOnByTheNextNeverClears)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mLines.push_back(Line(1300, 798, 1600, 798, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 1347, 704, 1373, 793));
    NavGraph g;
    g.Build(in);
    World world;
    Entity saw = MakeEntity(EntityKind::eDrill, 9, 1347, 704, 1373, 793);
    saw.mSwitch = 5;
    saw.mInputs[0] = 1;
    saw.mInputs[1] = 1;
    world.mEntities.push_back(saw);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(g.NodeAt(1339, 798, false), g.NodeAt(1439, 798, false), nullptr, path));
    ASSERT_EQ(path.size(), 4u);
    ASSERT_NE(GoToTask::SweepOver(g, world, g.Edges()[path[0]].mTo), nullptr);
    // (one cell of the way into it: on out from under it to the first cell it doesn't reach)
    const std::vector<s32> out = GoToTask::RollOutPast(g, world, path, 1);
    ASSERT_FALSE(out.empty());
    EXPECT_EQ(GoToTask::SweepOver(g, world, g.Edges()[out.back()].mTo), nullptr);
    EXPECT_GT(g.Nodes()[g.Edges()[out.back()].mTo].mX, 1373);
    EXPECT_LT(g.Nodes()[g.Edges()[out.back()].mTo].mX, 1439);
    // (the second saw down over 1439 for good: the whole way never clear, the roll out from under the first is)
    SweepAt second;
    second.mId = 2;
    second.mX1 = 1447;
    second.mX2 = 1473;
    second.mY1 = 760;
    second.mY2 = 793;
    second.mVertical = true;
    second.mPhase = 1;
    second.mOffset = 100 * 256;
    second.mTravel = 100 * 256;
    second.mByMiddle = true;
    world.mSweeps.push_back(second);
    const bool whole = GoToTask::SweepsClear(g, world, path, path.size(), 0, true);
    const bool roll = GoToTask::SweepsClear(g, world, out, out.size(), 0, true);
    EXPECT_FALSE(whole);
    EXPECT_TRUE(roll);
    EXPECT_TRUE(GoToTask::RollAloneClear(path.size(), out.size(), whole, roll));
    // (with the whole way clear it is rolled through as before; with the roll not clear, not at all)
    EXPECT_FALSE(GoToTask::RollAloneClear(path.size(), out.size(), true, true));
    EXPECT_FALSE(GoToTask::RollAloneClear(path.size(), out.size(), false, false));
}

// AO: a ring's blast takes the Sligs that stand within the reach of the still bombs of its screen, as a mine's blast takes a Slig
// asleep by it (SleeperMines). The Rupture Farms return's path 16, Slig#7012 between the UXBs of 6486 and 6534.
TEST(BotDomain, ARingBlastKillsASligByTheBombsInAo)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 1000, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mRing = true;
    Entity uxb = MakeEntity(EntityKind::eUxb, 20, 600, 80, 624, 100);
    uxb.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(uxb);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 30, 625, 50, 649, 100));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 31, 900, 50, 924, 100));
    // (a disarmed UXB goes up with the ring too, and takes the Slig by it)
    Entity off = MakeEntity(EntityKind::eUxb, 22, 300, 80, 324, 100);
    off.mSwitch = World::HazardSwitch(22);
    off.mGone = true;
    world.mEntities.push_back(off);
    UxbAt offAt;
    offAt.mX = 312;
    offAt.mY = 100;
    offAt.mOff = true;
    world.mUxbs.push_back(offAt);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 32, 330, 50, 354, 100));
    const Domain d = Domain::Build(g, world, g.NodeAt(465, 100, false), nullptr);
    s32 blasts = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (d.mSteps[a.mTag].mKind != StepKind::eRingBlast)
        {
            continue;
        }
        blasts++;
        EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(30), 2}), a.mEffects.end()) << a.mName;
        EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(32), 2}), a.mEffects.end()) << a.mName;
        EXPECT_EQ(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(31), 2}), a.mEffects.end()) << a.mName;
        // (and from out of the disarmed one's reach)
        EXPECT_FALSE(Domain::InBlast(312, 100, g.Nodes()[d.mSteps[a.mTag].mEdge].mX, 100, false)) << a.mName;
    }
    EXPECT_GE(blasts, 1) << d.Text();
}

// AO: with no ring and none to be had here, a ring is fetched from the next path that has a giver, by the exit into it, and back
// (the only ways out on that errand are the ones back)
TEST(BotDomain, ARingIsFetchedFromTheNextPathWithAGiverInAo)
{
    NavInput in;
    in.mIsAe = false;
    in.mPath = 16;
    in.mCamW = 1024;
    in.mCamH = 480;
    // (the way out a drop off the floor's end, as in BotNav.TheWayOutCanBeADropOffTheEndOfAFloor; AO's cells are 240..615 of a camera)
    in.mLines.push_back(Line(230, 100, 520, 100, 0));
    NavFeature exit = Feature(FeatureKind::ePathExit, 530, 160, 700, 280);
    exit.mAnyScale = true;
    exit.mDestPath = 18;
    exit.mDestLevel = 3;
    in.mFeatures.push_back(exit);
    NavGraph g;
    g.Build(in);
    World world;
    Entity mine = MakeEntity(EntityKind::eMine, 20, 303, 80, 327, 104);
    mine.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(mine);
    const auto fetches = [&](const Domain& d)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eRingFetch)
            {
                n++;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kRing, 1}), a.mEffects.end());
                EXPECT_EQ(d.mSteps[a.mTag].mOther, 18u);
            }
        }
        return n;
    };
    EXPECT_EQ(fetches(Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr)), 0);
    world.mRingPaths.insert(18);
    world.mRingLevel = 3;
    const Domain d = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr);
    std::string exits;
    for (const NavExit& x : g.Exits())
    {
        exits += " node " + std::to_string(x.mNode) + (x.mNode >= 0 ? " at " + std::to_string(g.Nodes()[x.mNode].mX) + " region " + std::to_string(d.mRegions[x.mNode]) : std::string()) + " dest " +
                 std::to_string(g.Input().mFeatures[x.mFeature].mDestPath);
    }
    ASSERT_GE(fetches(d), 1) << "nodes " << g.Nodes().size() << ", exits:" << exits << "\n" << d.Text();
    // (and with it the mine is blown up)
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Switch(World::HazardSwitch(20)), 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << d.Text();
    EXPECT_EQ(d.mSteps[d.mActions[plan.mSteps.front()].mTag].mKind, StepKind::eRingFetch);
    ASSERT_GE(g.Exits().size(), 1u);
    EXPECT_TRUE(::Bot::Bot::RingErrandExit(g, 0, 18, StepKind::eExit));
    EXPECT_FALSE(::Bot::Bot::RingErrandExit(g, 0, 19, StepKind::eExit));
    EXPECT_FALSE(::Bot::Bot::RingErrandExit(g, 0, 18, StepKind::eRingFetch));
}

// AO: a ring errand to the next path, given up (no way back with the ring, as in Scrabania's path 4 -> 6, where the bot went
// out and back six times to STUCK "back and forth between paths"), is not planned again from the same path while nothing there
// has changed; it is once something has. The setup of ARingIsFetchedFromTheNextPathWithAGiverInAo: the mine is only had by
// the fetch.
TEST(BotDomain, ARingErrandGivenUpIsLeftOutOfThePlanTillSomethingChanges)
{
    NavInput in;
    in.mIsAe = false;
    in.mPath = 4;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(230, 100, 520, 100, 0));
    NavFeature exit = Feature(FeatureKind::ePathExit, 530, 160, 700, 280);
    exit.mAnyScale = true;
    exit.mDestPath = 6;
    exit.mDestLevel = 9;
    in.mFeatures.push_back(exit);
    NavGraph g;
    g.Build(in);
    World world;
    Entity mine = MakeEntity(EntityKind::eMine, 20, 303, 80, 327, 104);
    mine.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(mine);
    world.mRingPaths.insert(6);
    world.mRingLevel = 9;
    const Domain d = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr);
    const std::vector<Goap::Fact> goal{{Key::Switch(World::HazardSwitch(20)), 1}};
    std::map<s32, u64> givenUp;
    const auto usable = [&](u64 stateNow)
    {
        std::vector<Goap::Action> out;
        for (const Goap::Action& a : d.mActions)
        {
            if (!::Bot::BotMemory::RingFetchGivenUp(d, a, givenUp, 9, 4, stateNow))
            {
                out.push_back(a);
            }
        }
        return out;
    };
    // Before: the errand is the plan
    const Goap::Plan before = Goap::Planner::Find(d.mStart, goal, usable(77));
    ASSERT_TRUE(before.mFound) << before.mMiss << "\n" << d.Text();
    // Given up from path 4 with the world as it is: no plan for the mine (the errand isn't planned again)
    givenUp[::Bot::BotMemory::RingErrandKey(9, 4, 6)] = 77;
    EXPECT_FALSE(Goap::Planner::Find(d.mStart, goal, usable(77)).mFound);
    // Something changed in path 4 since: planned again
    EXPECT_TRUE(Goap::Planner::Find(d.mStart, goal, usable(78)).mFound);
    // Given up from another path: no matter here
    givenUp.clear();
    givenUp[::Bot::BotMemory::RingErrandKey(9, 5, 6)] = 77;
    EXPECT_TRUE(Goap::Planner::Find(d.mStart, goal, usable(77)).mFound);
}

// AO, saving them: a plan that has him take on the Shrykull's power from a bird portal's group ranks before one that doesn't
// (Bot's goal order, PlanGainsShrykull). The Rupture Farms return's path 16, #6002 led to #8005 before the way west for #1003.
TEST(BotDomain, APlanThatGainsTheShrykullIsKnownInAo)
{
    Domain d;
    const auto action = [&d](const std::string& name, StepKind kind, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects)
    {
        DomainStep step;
        step.mKind = kind;
        Goap::Action a;
        a.mName = name;
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mCost = 100;
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(a);
    };
    action("Rescue Mudokon#6002 via BirdPortal#8004 with the 1 waiting there, for the Shrykull", StepKind::eRescue, {{Key::Mud(6002), 0}}, {{Key::Mud(6002), 1}, {Key::kShrykull, 1}});
    action("Rescue Mudokon#1003 via BirdPortal#1002", StepKind::eRescue, {{Key::Mud(1003), 0}}, {{Key::Mud(1003), 1}});
    const Goap::Plan group = Goap::Planner::Find(d.mStart, {{Key::Mud(6002), 1}}, d.mActions);
    const Goap::Plan plain = Goap::Planner::Find(d.mStart, {{Key::Mud(1003), 1}}, d.mActions);
    ASSERT_TRUE(group.mFound && plain.mFound);
    EXPECT_TRUE(::Bot::Bot::PlanGainsShrykull(group, d.mActions, d));
    EXPECT_FALSE(::Bot::Bot::PlanGainsShrykull(plain, d.mActions, d));
    // (not when he has it already)
    d.mStart.Set(Key::kShrykull, 1);
    EXPECT_FALSE(::Bot::Bot::PlanGainsShrykull(group, d.mActions, d));
}

// A follower's way walks on from its floor onto the next at the same height before it drops off onto the next screen: that drop is
// its screen drop all the same (AoScreenDropEdge). The Rupture Farms return's path 16, #6002 from 5435,313 over onto the floor of
// 6304..6622 and off its end into the hole down to 693.
TEST(BotAoSaves, AFollowerWalkedOntoTheNextFloorIsCalledOffItsEnd)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(100, 400, 250, 400, 0));
    in.mLines.push_back(Line(250, 400, 400, 400, 0));
    in.mLines.push_back(Line(250, 779, 610, 779, 0));
    NavGraph g;
    g.Build(in);
    // (the leftmost and rightmost cells of the two floors at 400)
    s32 mud = -1;
    s32 last = -1;
    for (s32 n = 0; n < static_cast<s32>(g.Nodes().size()); n++)
    {
        if (g.Nodes()[n].mY != 400 || g.Nodes()[n].mHalf)
        {
            continue;
        }
        mud = mud < 0 || g.Nodes()[n].mX < g.Nodes()[mud].mX ? n : mud;
        last = last < 0 || g.Nodes()[n].mX > g.Nodes()[last].mX ? n : last;
    }
    const s32 portal = g.NodeAt(587, 779, false, 12);
    ASSERT_GE(mud, 0);
    ASSERT_GE(portal, 0);
    ASSERT_NE(g.Nodes()[mud].mLine, g.Nodes()[last].mLine);
    const s32 edge = Domain::AoScreenDropEdge(g, mud, portal);
    ASSERT_GE(edge, 0);
    EXPECT_GE(g.Nodes()[g.Edges()[edge].mFrom].mX, 375);
    EXPECT_EQ(g.Nodes()[g.Edges()[edge].mTo].mY, 779);
}

// Trap doors on one switch that shut themselves, some starting open and some shut, take turns for good (TrapCycle). Measured
// in the Rupture Farms' path 20 with Abe outside the zone of their switch (at 1264,712): the doors of 1453 and 1503 (start open)
// begin to open at frame 21, are shut again by frame 59; the door of 1353 (start shut, before them in the game's order)
// opens at 60, is shut again by 98, the frame the others open again: 77 frames round.
TEST(BotTrapCycle, DoorsThatStartBothWaysTakeTurnsAsMeasured)
{
    EXPECT_TRUE(TrapCycle::Cycles({false, true, true}, {true, true, true}));
    EXPECT_FALSE(TrapCycle::Cycles({true, true}, {true, true}));
    EXPECT_FALSE(TrapCycle::Cycles({false, true}, {false, true}));

    TrapCycle cycle;
    cycle.mSwitchValue = 0;
    TrapCycle::Door a;
    a.mStartOpen = false;
    TrapCycle::Door b;
    b.mStartOpen = true;
    b.mState = TrapCycle::State::eOpening;
    b.mLeft = 9;
    cycle.mDoors = {a, b, b};
    // (frame 21 is t = 0)
    const std::vector<std::vector<u8>> shut = cycle.ShutAhead(200, false);
    const auto from = [&shut](std::size_t door, s32 frame)
    {
        return shut[door][static_cast<std::size_t>(frame - 21)];
    };
    EXPECT_EQ(from(0, 59), 1);
    EXPECT_EQ(from(0, 60), 0);
    EXPECT_EQ(from(0, 97), 0);
    EXPECT_EQ(from(0, 98), 1);
    for (const std::size_t door : {1u, 2u})
    {
        EXPECT_EQ(from(door, 21), 0);
        EXPECT_EQ(from(door, 58), 0);
        EXPECT_EQ(from(door, 59), 1);
        EXPECT_EQ(from(door, 97), 1);
        EXPECT_EQ(from(door, 98), 0);
        // (77 frames round)
        EXPECT_EQ(from(door, 135), 0);
        EXPECT_EQ(from(door, 136), 1);
        EXPECT_EQ(from(door, 175), 0);
    }
    // Never are they all floor at once for more than a frame or two: crossing them all takes timing each
    s32 together = 0;
    for (std::size_t t = 0; t < shut[0].size(); t++)
    {
        together += shut[0][t] && shut[1][t] ? 1 : 0;
    }
    EXPECT_LE(together, 6);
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

TEST(BotStart, AnAwakeSligOnHisScreenIsNoTimeToStandForTheFirstSave)
{
    NavInput in = AoInput();
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1000, 1274, 1800, 1274, 0));
    NavGraph g;
    g.Build(in);
    SligAt slig;
    slig.mX = 1589;
    slig.mY = 1172;
    EXPECT_TRUE(::Bot::Bot::NoWaitForFirstSave(g, {slig}, {}, 1364, 1274, false));
    SligAt asleep = slig;
    asleep.mAsleep = true;
    SligAt possessed = slig;
    possessed.mPossessed = true;
    SligAt half = slig;
    half.mHalf = true;
    SligAt away = slig;
    away.mX = 2200;
    EXPECT_FALSE(::Bot::Bot::NoWaitForFirstSave(g, {asleep, possessed, half, away}, {}, 1364, 1274, false));
    EXPECT_FALSE(::Bot::Bot::NoWaitForFirstSave(g, {}, {}, 1364, 1274, false));
}

TEST(BotAoSaves, ATrapDoorOverAFallTooLongIsNoWayDown)
{
    const auto falls = [](s32 floorY, bool soft)
    {
        NavInput in = AoInput();
        in.mSaves = true;
        in.mFallForgive = 240;
        in.mLines.push_back(Line(1177, 712, 1353, 712, 0));
        in.mLines.push_back(Line(1378, 712, 1452, 712, 0));
        in.mLines.push_back(Line(1132, floorY, 1803, floorY, 0));
        NavFeature trap = Feature(FeatureKind::eTrapDoor, 1353, 712, 1377, 736);
        trap.mSwitch = 15;
        trap.mB = 20;
        in.mFeatures.push_back(trap);
        if (soft)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 1132, floorY - 20, 1803, floorY + 4));
        }
        NavGraph g;
        g.Build(in);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            // (any fall by the door down to that floor: one a plain fall off the door's edge already makes is not made again for it)
            n += e.mKind == EdgeKind::eFall && g.Nodes()[e.mFrom].mY == 712 && g.Nodes()[e.mFrom].mX >= 1314 && g.Nodes()[e.mFrom].mX <= 1400 && g.Nodes()[e.mTo].mY == floorY ? 1 : 0;
        }
        return n;
    };
    EXPECT_EQ(falls(1275, false), 0);
    EXPECT_GT(falls(1275, true), 0);
}

TEST(BotAoSaves, TrapDoorsThatTakeTurnsAreCrossedAsTimed)
{
    const auto build = [](bool cycles, NavGraph& g)
    {
        NavInput in = AoInput();
        in.mSaves = true;
        in.mLines.push_back(Line(1177, 712, 1353, 712, 0));
        in.mLines.push_back(Line(1378, 712, 1452, 712, 0));
        in.mLines.push_back(Line(1479, 712, 1503, 712, 0));
        in.mLines.push_back(Line(1527, 712, 1578, 712, 0));
        in.mLines.push_back(Line(1132, 1012, 1803, 1012, 0));
        for (const s32 x : {1353, 1453, 1503})
        {
            NavFeature trap = Feature(FeatureKind::eTrapDoor, x, 712, x + 24, 736);
            trap.mSwitch = 15;
            trap.mStartClosed = x == 1353;
            trap.mB = 20;
            trap.mCycles = cycles;
            trap.mId = static_cast<u32>(x);
            in.mFeatures.push_back(trap);
        }
        g.Build(in);
    };
    NavGraph g;
    build(true, g);
    const s32 before = g.NodeAt(1339, 712, false, 12);
    const s32 on = g.NodeAt(1364, 712, false, 12);
    const s32 past = g.NodeAt(1389, 712, false, 12);
    ASSERT_GE(before, 0);
    ASSERT_GE(on, 0);
    ASSERT_GE(past, 0);
    const NavEdge* walk = nullptr;
    for (const NavEdge& e : g.Edges())
    {
        walk = e.mFrom == before && e.mTo == on && e.mKind == EdgeKind::eWalk ? &e : walk;
    }
    ASSERT_NE(walk, nullptr);
    EXPECT_FALSE(g.Condition(*walk, nullptr, nullptr));
    EXPECT_GE(g.Nodes()[on].mSweep, 0);
    EXPECT_LT(g.Nodes()[before].mSweep, 0);
    EXPECT_LT(g.Nodes()[past].mSweep, 0);
    // (still fallen through only while open)
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == on && e.mKind == EdgeKind::eFall)
        {
            EXPECT_TRUE(g.Condition(e, nullptr, nullptr));
        }
    }

    // Timed: the door's cell is where it "kills" while it is open
    World world;
    Entity door = MakeEntity(EntityKind::eDrill, 1353, 1353, 682, 1377, 717);
    door.mInputs[1] = 1;
    world.mEntities.push_back(door);
    ASSERT_NE(GoToTask::SweepOver(g, world, on), nullptr);
    EXPECT_EQ(GoToTask::SweepOver(g, world, before), nullptr);
    EXPECT_EQ(GoToTask::SweepOver(g, world, past), nullptr);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(before, past, nullptr, path));
    SweepAt sweep;
    sweep.mId = 1353;
    sweep.mX1 = 1353;
    sweep.mY1 = 682;
    sweep.mX2 = 1377;
    sweep.mY2 = 717;
    sweep.mVertical = true;
    sweep.mPhase = 1;
    sweep.mByMiddle = true;
    sweep.mShutAt.assign(200, 1);
    world.mSweeps.push_back(sweep);
    EXPECT_TRUE(GoToTask::SweepsClear(g, world, path, path.size()));
    // (open now: no)
    world.mSweeps[0].mShutAt.assign(200, 0);
    EXPECT_FALSE(GoToTask::SweepsClear(g, world, path, path.size()));
    // (shut long enough to be over it, then open: yes; open before he is over it: no)
    world.mSweeps[0].mShutAt.assign(200, 0);
    std::fill(world.mSweeps[0].mShutAt.begin(), world.mSweeps[0].mShutAt.begin() + 60, 1);
    EXPECT_TRUE(GoToTask::SweepsClear(g, world, path, path.size()));
    world.mSweeps[0].mShutAt.assign(200, 1);
    std::fill(world.mSweeps[0].mShutAt.begin() + 4, world.mSweeps[0].mShutAt.begin() + 40, 0);
    EXPECT_FALSE(GoToTask::SweepsClear(g, world, path, path.size()));

    // Not taking turns: crossed as its switch is
    NavGraph plain;
    build(false, plain);
    const s32 pb = plain.NodeAt(1339, 712, false, 12);
    const s32 po = plain.NodeAt(1364, 712, false, 12);
    for (const NavEdge& e : plain.Edges())
    {
        if (e.mFrom == pb && e.mTo == po && e.mKind == EdgeKind::eWalk)
        {
            EXPECT_TRUE(plain.Condition(e, nullptr, nullptr));
        }
    }
    EXPECT_LT(plain.Nodes()[po].mSweep, 0);
    // (and only the timed ones are left out of the cross-just-after-they-shut handling)
    EXPECT_TRUE(GoToTask::TimedTrapSwitch(g, 15));
    EXPECT_FALSE(GoToTask::TimedTrapSwitch(plain, 15));
}

// AO, saving them: the hop along the tunnel's floor over the door of 1353 (open all but 4 frames in 42 while he is in its zone)
// and the meat saw of 1378 (the Rupture Farms' path 20: "When the first grinder is going up, jump to get past it"). It is let be
// and timed as a whole: in the air over the door it is nothing, over the saw's cell the saw must be up. The walk is no good
// while the door is open.
TEST(BotAoSaves, AHopOverADoorThatTakesTurnsAndASawIsTimedInTheAir)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(1177, 712, 1353, 712, 0));
    in.mLines.push_back(Line(1378, 712, 1452, 712, 0));
    in.mLines.push_back(Line(1132, 1275, 1803, 1275, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 1353, 712, 1377, 736);
    trap.mSwitch = 15;
    trap.mStartClosed = true;
    trap.mB = 20;
    trap.mCycles = true;
    trap.mId = 1353;
    in.mFeatures.push_back(trap);
    NavFeature saw = Feature(FeatureKind::eSweep, 1378, 645, 1402, 735);
    saw.mId = 1378;
    in.mFeatures.push_back(saw);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1339, 712, false, 12);
    const s32 to = g.NodeAt(1414, 712, false, 12);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    s32 hopEdge = -1;
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        const NavEdge& e = g.Edges()[i];
        hopEdge = e.mFrom == from && e.mTo == to && e.mKind == EdgeKind::eHop ? static_cast<s32>(i) : hopEdge;
    }
    ASSERT_GE(hopEdge, 0);
    EXPECT_TRUE(GoToTask::AoHopOverSweep(g, g.Edges()[hopEdge]));
    // (not in a run that doesn't save them)
    NavInput plainIn = in;
    plainIn.mSaves = false;
    NavGraph plain;
    plain.Build(plainIn);
    for (const NavEdge& e : plain.Edges())
    {
        EXPECT_FALSE(e.mKind == EdgeKind::eHop && GoToTask::AoHopOverSweep(plain, e));
    }

    World world;
    SweepAt door;
    door.mId = 1353;
    door.mX1 = 1353;
    door.mY1 = 682;
    door.mX2 = 1377;
    door.mY2 = 717;
    door.mVertical = true;
    door.mPhase = 1;
    door.mByMiddle = true;
    door.mShutAt.assign(200, 0);
    world.mSweeps.push_back(door);
    const std::vector<s32> hop = {hopEdge};
    // (the door open throughout: the hop is clear, the walk onto it isn't)
    EXPECT_TRUE(GoToTask::SweepsClear(g, world, hop, 1));
    std::vector<s32> walk;
    ASSERT_TRUE(g.FindPath(from, g.NodeAt(1389, 712, false, 12), [&g](const NavEdge& e) { return e.mKind == EdgeKind::eWalk ? 1 : -1; }, walk));
    EXPECT_FALSE(GoToTask::SweepsClear(g, world, walk, walk.size()));
    // (the saw down on its floor as he goes over: no; up: yes)
    SweepAt down;
    down.mId = 1378;
    down.mX1 = 1373;
    down.mY1 = 686;
    down.mX2 = 1397;
    down.mY2 = 710;
    down.mVertical = true;
    down.mSign = -1;
    down.mTravel = 65 * 256;
    down.mOffset = 0;
    down.mSpeed = 3 * 256;
    down.mPhase = 2;
    down.mRest = 25;
    down.mByMiddle = true;
    world.mSweeps.push_back(down);
    EXPECT_FALSE(GoToTask::SweepsClear(g, world, hop, 1));
    world.mSweeps[1].mX1 = 1373;
    world.mSweeps[1].mY1 = 617;
    world.mSweeps[1].mX2 = 1397;
    world.mSweeps[1].mY2 = 641;
    world.mSweeps[1].mOffset = 65 * 256;
    world.mSweeps[1].mPhase = 0;
    world.mSweeps[1].mPause = 100;
    EXPECT_TRUE(GoToTask::SweepsClear(g, world, hop, 1));
}

// AO: no chant with throwables in hand under a claw (its zap drops them live round him: Abe::VTakeDamage, eSecurityClaw),
// and a bird portal the plan goes through later is chanted open before the sack is had. Rupture Farms' path 15: back on the
// ledge of 8757,694 at the boom machine, the portal of 8761 below chanted open with grenades in hand under the claw of
// 8544, dead each time.
TEST(BotAoSaves, ABirdPortalUnderAClawIsChantedOpenBeforeTheGrenades)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 794, 900, 794, 0));
    in.mLines.push_back(Line(700, 694, 900, 694, 0));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 752, 734, 776, 794));
    NavGraph g;
    g.Build(in);
    AbeState abe;
    abe.mX = 762;
    abe.mY = 694;
    World world;
    RockAt idle;
    idle.mX = 764;
    idle.mY = 794;
    world.mAoPortalsIdle.push_back(idle);
    // no claw: nothing to fear, the sack as before
    EXPECT_FALSE(GoToTask::ClawScattersThrowables(world, g, abe));
    EXPECT_EQ(GetRocksTask::PortalBeforeSack(world, g, abe, true), -1);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 13001, 532, 620, 556, 640));
    // a claw, nothing in hand: the chant is safe, and the portal crossed later is chanted open first
    EXPECT_FALSE(GoToTask::ClawScattersThrowables(world, g, abe));
    EXPECT_EQ(GetRocksTask::PortalBeforeSack(world, g, abe, true), 0);
    // not crossed later: the sack as before
    EXPECT_EQ(GetRocksTask::PortalBeforeSack(world, g, abe, false), -1);
    // open already: the sack
    RockAt open;
    open.mX = 764;
    open.mY = 764;
    world.mPortalsOpen.push_back(open);
    EXPECT_EQ(GetRocksTask::PortalBeforeSack(world, g, abe, true), -1);
    world.mPortalsOpen.clear();
    // grenades in hand under the claw: no chant
    world.mRocks = 2;
    EXPECT_TRUE(GoToTask::ClawScattersThrowables(world, g, abe));
    EXPECT_EQ(GetRocksTask::PortalBeforeSack(world, g, abe, true), -1);
    // the claw gone: the chant is safe again
    world.mEntities.back().mGone = true;
    EXPECT_FALSE(GoToTask::ClawScattersThrowables(world, g, abe));
    // AE: as it was
    world.mEntities.back().mGone = false;
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_FALSE(GoToTask::ClawScattersThrowables(world, ga, abe));
}

TEST(BotAoSaves, NoTakeOverIsChantedLevelWithAnotherSligAwakeOnItsScreen)
{
    const auto count = [](const Domain& d, bool wantDead, std::string* names)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            *names += a.mName + "\n";
            if (a.mName.rfind("Take over Slig#2000", 0) == 0 && a.mName.find(",213") != std::string::npos)
            {
                n++;
                EXPECT_EQ(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(2002), 2}) != a.mPre.end(), wantDead) << a.mName;
            }
        }
        return n;
    };
    // (with it awake: none that does not want it dead first, if any at all)
    std::string names;
    count(LevelSligOnLedge(false), true, &names);
    // (with it dead, as it is)
    names.clear();
    EXPECT_GT(count(LevelSligOnLedge(true), false, &names), 0) << names;
}

// AO, saving them: the take-over's deaths are counted by the Slig and the cell chanted from (Bot::TakeOverKey), not by its
// name: the pair's take-over and its walks on to shoot the Sligs of the next screens are one take-over.
TEST(BotAoSaves, ATakeOversDeathsCountForAllItsNames)
{
    const Domain d = PairOnScreens(true, false, false);
    std::set<u64> keys;
    s32 named = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Take over Slig#2000 for Slig#2001 to shoot, then that one, from ", 0) == 0)
        {
            named++;
            keys.insert(::Bot::Bot::TakeOverKey(d, a));
        }
        if (a.mName.rfind("Cross ", 0) == 0)
        {
            EXPECT_EQ(::Bot::Bot::TakeOverKey(d, a), 0u);
        }
    }
    EXPECT_GE(named, 2);
    EXPECT_EQ(keys.size(), 1u);
    EXPECT_EQ(keys.count(0u), 0u);
}

// AO, saving them, the Rupture Farms return's path 16: out of the shadow of 3458..3534 on the floor of 795 and along it to the
// way down at 3637, with Slig#9010 walking 3351..3549 of that floor (a stand of 30 at each end, 30 before it shoots): only as it
// walks away from all of 3537..3637 with time for it. Walked out whenever, he was shot there 24 to 79 times a seed.
TEST(BotAoSaves, OutOfAShadowOnAWalkingSligsFloorOnlyAsItWalksAwayWithRoom)
{
    SligAt s;
    s.mBeatMin = 3351;
    s.mBeatMax = 3549;
    s.mBeatPause = 30;
    s.mSightDelay = 30;
    const s32 need = 30 + 100 * 10 / 19;
    // (walking away, past the stretch's near end: 179 to walk, 74 frames, and the stand and the wait)
    s.mX = 3530;
    s.mFacingLeft = true;
    EXPECT_TRUE(GoToTask::BeatRoom(s, 3537, 3637, need));
    // (nearly at the end it walks to: it turns too soon)
    s.mX = 3380;
    EXPECT_FALSE(GoToTask::BeatRoom(s, 3537, 3637, need));
    // (facing the stretch)
    s.mX = 3450;
    s.mFacingLeft = false;
    EXPECT_FALSE(GoToTask::BeatRoom(s, 3537, 3637, need));
    // (on the stretch itself)
    s.mX = 3545;
    s.mFacingLeft = true;
    EXPECT_FALSE(GoToTask::BeatRoom(s, 3537, 3637, need));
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

TEST(BotBeatWay, ASligThatWaitsToShootIsGotPastWhereHeIsOutOfItsLineBeforeItsWaitEnds)
{
    NavGraph g;
    g.Build(AoDashFloor());
    World world;
    // Walking away from him: past it from behind (by 490), on to the ledge's hoist at 700 and up it, about 45 frames after it has
    // him in front of it
    world.mSligs.push_back(DashSlig(450, false, 60));
    EXPECT_TRUE(BeatWayTask::Unshot(g, world, false, DashPoses(400, 6, 700, 4, 60)));
    // One that shoots at once: not
    world.mSligs[0].mSightDelay = 0;
    EXPECT_FALSE(BeatWayTask::Unshot(g, world, false, DashPoses(400, 6, 700, 4, 60)));
    // Nor where he stays on its floor past its wait
    world.mSligs[0].mSightDelay = 60;
    EXPECT_FALSE(BeatWayTask::Unshot(g, world, false, DashPoses(400, 6, 700, 200, 0)));
    // Nor up too late: 40 frames at the hoist
    EXPECT_FALSE(BeatWayTask::Unshot(g, world, false, DashPoses(400, 6, 700, 40, 60)));
}

TEST(BotBeatWay, ASligThatWaitsToShootStillShootsWhatRunsAtItFromWithinThreeCells)
{
    NavGraph g;
    g.Build(AoDashFloor());
    World world;
    // Coming at him: run at it from 380 and on past it, a dozen frames within three cells of it
    world.mSligs.push_back(DashSlig(520, true, 60));
    EXPECT_FALSE(BeatWayTask::Unshot(g, world, false, DashPoses(380, 4, 700, 26, 60)));
    // Seen walking on to the hoist, away from it, and up it at once: through
    world.mSligs[0].mX = 620;
    EXPECT_TRUE(BeatWayTask::Unshot(g, world, false, DashPoses(690, 4, 700, 26, 60)));
}

TEST(BotAoLead, ACellToCallAMudokonOffItsFloorFromIsOneHeGetsToNearBy)
{
    // (a floor over two cameras: AO's cells are only on the part of each that is shown, 240..615 of its 1024)
    NavInput in = AoInput();
    in.mLines.push_back(Line(240, 100, 1639, 100, 0));
    NavGraph g;
    g.Build(in);
    const s32 a = NodeNear(g, 262, 100);
    const s32 b = NodeNear(g, 337, 100);
    const s32 c = NodeNear(g, 1612, 100);
    ASSERT_GE(a, 0);
    ASSERT_GE(b, 0);
    ASSERT_GE(c, 0);
    std::vector<s32> way;
    ASSERT_TRUE(g.FindPath(a, b, [](const NavEdge& e) { return e.mKind == EdgeKind::eWalk ? 10 : -1; }, way));
    EXPECT_TRUE(Domain::NearWay(g, way));
    // (the length of the floor: more edges than a near way has)
    ASSERT_TRUE(g.FindPath(a, c, [](const NavEdge& e) { return e.mKind == EdgeKind::eWalk ? 10 : -1; }, way));
    EXPECT_GT(static_cast<s32>(way.size()), Domain::kNearWayEdges);
    EXPECT_FALSE(Domain::NearWay(g, way));
}

// AO, saving them: a Mudokon called off the end of its floor is ground by a meat saw only with its middle in the saw's box
// (MeatSaw::GrindUpObjects), its way from the end down to where it lands. RuptureFarms' path 15, Secret A: #15016 at the end
// of 1439,798, the saw of 1447..1473 beside it, its way off to the left: "follow me" was never said for the saw, 900 frames.
TEST(BotRescue, AMudokonsDropOffItsFloorsEndIsSweptByAMeatSawOnlyWithItsMiddle)
{
    SweepAt saw;
    saw.mX1 = 1447;
    saw.mX2 = 1473;
    saw.mY1 = 740;
    saw.mY2 = 790;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mPhase = 1;
    saw.mSpeed = 0;
    saw.mOffset = 100 * 256;
    saw.mTravel = 100 * 256;
    saw.mByMiddle = true;
    // (its way to the left, away from the saw: clear)
    EXPECT_FALSE(RescueTask::DropSwept(saw, 1439, 798, 1414, 1174, false));
    // (a drill, that kills what touches it: the half width of the Mudokon too)
    saw.mByMiddle = false;
    EXPECT_TRUE(RescueTask::DropSwept(saw, 1439, 798, 1414, 1174, false));
    // (its way under the saw: swept either way)
    saw.mByMiddle = true;
    EXPECT_TRUE(RescueTask::DropSwept(saw, 1439, 798, 1464, 1174, false));
    // (parked for good: never)
    saw.mPhase = 0;
    saw.mWillStart = false;
    EXPECT_FALSE(RescueTask::DropSwept(saw, 1439, 798, 1464, 1174, false));
}

// AO, saving them: a Slig asleep on the screen of a bird portal, a floor off it, is woken by the chant and the hello there
// (Slig::Brain_Sleeping), and is a grenade's from a floor level with its own across a gap. RuptureFarms' path 15, Secret A:
// Slig#16007 asleep at 1589,1174 over the portal of 1591,1280; "Drop down and sneak 1 step to the right, crouch, arm the
// grenade, and throw it to the right".
TEST(BotGrenadeTargets, AnAoSligAsleepOverAPortalIsWokenByItAndAGrenadesFromAFloorLevelWithIt)
{
    NavInput in;
    in.mIsAe = false;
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
    ae.mIsAe = true;
    EXPECT_FALSE(Domain::WokenByPortal(ae, world, slig));
    NavInput any = in;
    any.mSaves = false;
    EXPECT_FALSE(Domain::WokenByPortal(any, world, slig));
}

// AO, saving them: a Mudokon following him walks on to its floor's end as he goes off, setting off once he is more than two
// cells from it (a turn first, 10 frames, where he faces it), at 2.9 a frame, under a meat saw on the way: he goes when it will
// be up as it comes by. RuptureFarms' path 15, Secret A: #15016 from 1489 to the end of 1439,798 under the saw of 1447..1473
// (65 of stroke at 3 a frame, 30 at the top), he at 1439 facing it: the walk off left pressed at 3025 as the saw went down
// (en8), it set off at 3039 and the saw came down on it at 1469. Taken as setting off 26..42 frames on, that was clear.
TEST(BotRescue, AFollowerIsSentUnderAMeatSawOnlyWhenItWillBeUpAsItComesBy)
{
    const auto saw = [](s32 phase, s32 offset, s32 pause)
    {
        SweepAt s;
        s.mX1 = 1447;
        s.mX2 = 1473;
        s.mY1 = 706 + 65 - offset;
        s.mY2 = 730 + 65 - offset;
        s.mVertical = true;
        s.mSign = -1;
        s.mTravel = 65 * 256;
        s.mOffset = offset * 256;
        s.mSpeed = 3 * 256;
        s.mPhase = phase;
        s.mPause = pause;
        s.mRest = 30;
        s.mByMiddle = true;
        return s;
    };
    // (the set-off, as measured: 14 and 16 frames from the press with a turn, at two cells)
    EXPECT_GE(RescueTask::FollowerSetOff(1489, 1439, true, false), 13);
    EXPECT_LE(RescueTask::FollowerSetOff(1489, 1439, true, false), 14);
    EXPECT_LT(RescueTask::FollowerSetOff(1489, 1439, false, false), 6);
    // (a cell from it, he has another cell to go first)
    EXPECT_GT(RescueTask::FollowerSetOff(1489, 1464, false, false), RescueTask::FollowerSetOff(1489, 1439, false, false));
    // (en8's press, 9 frames into the saw's way down: on it)
    EXPECT_TRUE(RescueTask::FollowerSwept({saw(1, 65 - 27, 0)}, 1489, 1439, 798, false, 1439, true));
    // (at the top now, about to come down: on it)
    EXPECT_TRUE(RescueTask::FollowerSwept({saw(0, 65, 0)}, 1489, 1439, 798, false, 1439, true));
    // (on its way back up, nearly there, then resting 30 at the top: up all the while it comes by)
    EXPECT_FALSE(RescueTask::FollowerSwept({saw(2, 50, 0)}, 1489, 1439, 798, false, 1439, true));
    // (stopped up there for good: never)
    SweepAt stopped = saw(0, 65, 0);
    stopped.mWillStart = false;
    EXPECT_FALSE(RescueTask::FollowerSwept({stopped}, 1489, 1439, 798, false, 1439, true));
    // (not on its way: the saw past the end)
    EXPECT_FALSE(RescueTask::FollowerSwept({saw(0, 65, 0)}, 1439, 1414, 798, false, 1389, true));
}

// AO, saving them: waiting for a saw to be clear of a follower's way, not under a saw himself. RuptureFarms' path 15, Secret A:
// he waited for #15016 at 1464 under the saw of 1447..1473 and it came down on him (en8, 3097), three times; 1439 is clear.
// AO, saving them: a walk that would end under a meat saw at work goes on past it along the same floor. RuptureFarms' path 15,
// Secret A: "Cross walk 1439,798->1464,798" into the cell under the saw of 1447..1473, the lever at 1489 the next step; stood
// at 1464 between the two, the saw had him three times.
TEST(BotGoTo, AnAoWalkEndingUnderAMeatSawGoesOnPastIt)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mLines.push_back(Line(1300, 798, 1600, 798, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SweepAt s;
    s.mX1 = 1447;
    s.mX2 = 1473;
    s.mY1 = 706;
    s.mY2 = 730;
    s.mVertical = true;
    s.mSign = -1;
    s.mTravel = 65 * 256;
    s.mOffset = 65 * 256;
    s.mSpeed = 3 * 256;
    s.mPause = 10;
    s.mRest = 30;
    s.mByMiddle = true;
    world.mSweeps.push_back(s);
    const s32 under = g.NodeAt(1464, 798, false);
    ASSERT_GE(under, 0);
    const s32 past = ::Bot::Bot::PastSweptCells(g, world, false, true, under, 1414);
    ASSERT_NE(past, under);
    EXPECT_GT(g.Nodes()[past].mX, 1473);
    EXPECT_LE(g.Nodes()[past].mX, 1473 + 2 * NavGraph::GridStep(false));
    // (walked the other way, on the other side)
    EXPECT_LT(g.Nodes()[::Bot::Bot::PastSweptCells(g, world, false, true, under, 1514)].mX, 1447);
    // (not a cell clear of it, nor in a run that doesn't save them, nor with the saw stopped for good)
    const s32 clear = g.NodeAt(1414, 798, false);
    EXPECT_EQ(::Bot::Bot::PastSweptCells(g, world, false, true, clear, 1314), clear);
    EXPECT_EQ(::Bot::Bot::PastSweptCells(g, world, false, false, under, 1414), under);
    world.mSweeps[0].mWillStart = false;
    EXPECT_EQ(::Bot::Bot::PastSweptCells(g, world, false, true, under, 1414), under);
}

// AO, saving them: a lever pulled from under a meat saw that comes down within the pull is stepped away from first
// (UseTask::SweptUseCell). RuptureFarms' path 15, Secret A: the lever of 1489 pulled from 1464 under the saw of 1447..1473.
TEST(BotUse, AnAoLeverCellASawComesDownOnWithinThePullIsSwept)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(1300, 798, 1600, 798, 0));
    NavGraph g;
    g.Build(in);
    SweepAt s;
    s.mX1 = 1447;
    s.mX2 = 1473;
    s.mY1 = 706;
    s.mY2 = 730;
    s.mVertical = true;
    s.mSign = -1;
    s.mTravel = 65 * 256;
    s.mOffset = 65 * 256;
    s.mSpeed = 3 * 256;
    s.mPhase = 0;
    s.mPause = 10;
    s.mRest = 30;
    s.mByMiddle = true;
    const s32 under = g.NodeAt(1464, 798, false);
    const s32 beside = g.NodeAt(1414, 798, false);
    ASSERT_GE(under, 0);
    ASSERT_GE(beside, 0);
    EXPECT_TRUE(UseTask::SweptUseCell(g, {s}, under, 33));
    EXPECT_FALSE(UseTask::SweptUseCell(g, {s}, beside, 33));
    // (up and paused for longer than the pull: pulled at once)
    s.mPause = 80;
    EXPECT_FALSE(UseTask::SweptUseCell(g, {s}, under, 33));
    // (parked for good)
    s.mPause = 10;
    s.mWillStart = false;
    EXPECT_FALSE(UseTask::SweptUseCell(g, {s}, under, 33));
}

TEST(BotRescue, HeWaitsForAFollowersSawOutOfTheWayOfSawsHimself)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(1300, 798, 1600, 798, 0));
    NavGraph g;
    g.Build(in);
    SweepAt s;
    s.mX1 = 1447;
    s.mX2 = 1473;
    s.mY1 = 706;
    s.mY2 = 730;
    s.mVertical = true;
    s.mSign = -1;
    s.mTravel = 65 * 256;
    s.mOffset = 65 * 256;
    s.mSpeed = 3 * 256;
    s.mPhase = 0;
    s.mPause = 10;
    s.mRest = 30;
    s.mByMiddle = true;
    const s32 under = g.NodeAt(1464, 798, false);
    ASSERT_GE(under, 0);
    const s32 wait = RescueTask::SweepFreeWait(g, {s}, under, 1439, 40);
    ASSERT_GE(wait, 0);
    EXPECT_NE(wait, under);
    EXPECT_TRUE(g.Nodes()[wait].mX < 1447 || g.Nodes()[wait].mX > 1473) << g.Nodes()[wait].mX;
    // (of the cells either side, the one toward the end)
    EXPECT_LT(g.Nodes()[wait].mX, 1447);
    // (clear where he is: there)
    const s32 clear = g.NodeAt(1414, 798, false);
    EXPECT_EQ(RescueTask::SweepFreeWait(g, {s}, clear, 1439, 40), clear);
    // (parked for good: his own cell)
    s.mWillStart = false;
    EXPECT_EQ(RescueTask::SweepFreeWait(g, {s}, under, 1439, 40), under);
}

// AO, saving them, Scrabania's path 8: out by its left end into path 7's right end at 7808,1758, which has no way on but back
// ("in reach: 1 regions, 6 of 348 cells"): STUCK there, aosa/by4 and br2. Stuck with no plan in such a pocket just come into,
// the run goes back to the last save of the path it came from, and that path does not go into this one again.
TEST(BotLevel, StuckInAPocketOfAPathJustComeIntoGoesBackAndNotInAgain)
{
    const s32 k8 = 3008;
    const s32 k7 = 3007;
    const std::vector<s32> saves{k7, k8, k8, k7};
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(false, true, StuckWhy::eNoPlan, true, saves, k7), k8);
    // (not a pocket: more of the path in reach, or something to do in it)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(false, true, StuckWhy::eNoPlan, false, saves, k7), -1);
    // (stuck for another reason)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(false, true, StuckWhy::eLevelShut, true, saves, k7), -1);
    // (AE, or not saving them)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(true, true, StuckWhy::eNoPlan, true, saves, k7), -1);
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(false, false, StuckWhy::eNoPlan, true, saves, k7), -1);
    // (come in from another level: no path of this one to go back to)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(false, true, StuckWhy::eNoPlan, true, {4002, k7}, k7), -1);
    // (no save of this visit yet, or none before it)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(false, true, StuckWhy::eNoPlan, true, {k7, k8}, k7), -1);
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(false, true, StuckWhy::eNoPlan, true, {k7, k7}, k7), -1);
}

// AO: the portal's Slog of Scrabania's path 9 lost him in the well and stood by the portal at 4694, he at 3599, 1095 off: each
// time he set off for the portal he was turned back into the well, and the way out was given up after 3 (aosa/by4). One stood
// still on another screen, half a screen off or more, is not run from yet.
TEST(BotSlog, AoSlogStoodStillOnAnotherScreenFarOffIsNotRunFromYet)
{
    ::Bot::SlogAt slog;
    slog.mX = 4694;
    slog.mY = 325;
    slog.mChasing = true;
    slog.mMotion = 0;
    EXPECT_TRUE(::Bot::Bot::AoSlogStandsOff(false, slog, 3599, true));
    slog.mMotion = 24;
    EXPECT_TRUE(::Bot::Bot::AoSlogStandsOff(false, slog, 3599, true));
    // (running at him: run from it)
    slog.mMotion = 2;
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(false, slog, 3599, true));
    slog.mMotion = 0;
    // (on his screen, or near)
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(false, slog, 3599, false));
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(false, slog, 4300, true));
    // (not after him, or AE)
    slog.mChasing = false;
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(false, slog, 3599, true));
    slog.mChasing = true;
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(true, slog, 3599, true));
}

// What a pocket of a path is (Bot::IsPocket): Scrabania's path 7 from path 8's left end, 6 of 348 cells in one region, where he
// came in. Not the Scrabanian Temple's hub (57 of 72) nor its path 6 up on the ledge its portal took him to (30 of 298, away from
// where he came in): those were taken for pockets, and the way into them shut for good, STUCK in the hub (sc9_s1..s4).
TEST(BotLevel, APocketIsOneSmallRegionWhereHeCameIn)
{
    EXPECT_TRUE(::Bot::Bot::IsPocket(1, 6, 348, 7808, 1758, 7808, 1758));
    EXPECT_FALSE(::Bot::Bot::IsPocket(1, 57, 72, 2618, 215, 2618, 216));
    EXPECT_FALSE(::Bot::Bot::IsPocket(1, 30, 298, 1389, 213, 6709, 315));
    EXPECT_FALSE(::Bot::Bot::IsPocket(2, 6, 348, 7808, 1758, 7808, 1758));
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
    EXPECT_TRUE(GrenadeSligTask::MayTurnBeforeTheBlast(false, false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    // stood at the end, not yet turned: the same
    slig.mX = 2538;
    slig.mMotion = 0;
    EXPECT_TRUE(GrenadeSligTask::MayTurnBeforeTheBlast(false, false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    // turned and walking left: thrown for
    slig.mFacingLeft = true;
    slig.mMotion = 2;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    // walking right well off the end: thrown for
    slig.mFacingLeft = false;
    slig.mX = 1700;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    // stood in its beat near its end: it stays, thrown for (the Rupture Farms return's path 14, Slig#4003 at 665 of 478..1428)
    slig.mX = 2460;
    slig.mMotion = 0;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    slig.mMotion = 2;
    // a beat too short to walk it without a turn: as before, thrown for
    slig.mX = 650;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, false, slig, 500, 700, GrenadeSligTask::kAhead));
    // AE, a locker's, one asleep: as before
    slig.mX = 2357;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(true, false, slig, 1304, 2503, GrenadeSligTask::kAhead));
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, true, slig, 1304, 2503, GrenadeSligTask::kAhead));
    slig.mAsleep = true;
    EXPECT_FALSE(GrenadeSligTask::MayTurnBeforeTheBlast(false, false, slig, 1304, 2503, GrenadeSligTask::kAhead));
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
    in.mIsAe = false;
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


// RuptureFarms' path 15, Secret A as its data has it: the floor of 798, the meat saws of 1461 (no rest as sw14 is as it was) and
// 1537 (30 frames' rest as it is, none the other way), Lever#15009 of sw12 in 1453..1525 that turns sw13 and sw14 through a timer,
// the electric walls of sw13 at 1572 and sw14 at 1437, #15005 at 1614
static SweepAt Rf15Saw(s32 x1, s32 rest, s32 flipRest)
{
    SweepAt saw;
    saw.mX1 = x1;
    saw.mX2 = x1 + 24;
    saw.mY1 = 706;
    saw.mY2 = 729;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 65 * 256;
    saw.mSpeed = (rest > 0 ? 3 : 6) * 256;
    saw.mRest = rest;
    saw.mNextRest = rest;
    saw.mByMiddle = true;
    saw.mFlipSwitch = 14;
    saw.mFlipValue = 1;
    saw.mFlipRest = flipRest;
    return saw;
}

static NavInput Rf15Floor()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mLines.push_back(Line(1300, 798, 1650, 798, 0));
    NavFeature wall13 = Feature(FeatureKind::eBarrier, 1568, 727, 1576, 797);
    wall13.mSwitch = 13;
    wall13.mStartClosed = true;
    wall13.mBeam = true;
    in.mFeatures.push_back(wall13);
    return in;
}

// AO, saving them: a lever with a meat saw over the cell on one side of it is pulled from the other side (UseTask::SweepFreeSide)
TEST(BotUse, AnAoLeverIsPulledFromTheSideNoSawComesDownOn)
{
    NavInput in = Rf15Floor();
    NavGraph g;
    g.Build(in);
    Entity lever = MakeEntity(EntityKind::eLever, 15009, 1453, 796, 1525, 820);
    lever.mSwitch = 12;
    lever.mOp = 2;
    const std::vector<SweepAt> sweeps{Rf15Saw(1447, 30, 0), Rf15Saw(1523, 0, 30)};
    const s32 left = Domain::UseNode(g, lever, nullptr, -1);
    const s32 right = Domain::UseNode(g, lever, nullptr, 1);
    ASSERT_GE(left, 0);
    ASSERT_GE(right, 0);
    ASSERT_EQ(g.Nodes()[left].mX, 1464);
    ASSERT_EQ(g.Nodes()[right].mX, 1514);
    EXPECT_EQ(UseTask::SweepFreeSide(g, sweeps, lever, -1), 1);
    EXPECT_EQ(UseTask::SweepFreeSide(g, sweeps, lever, 1), 1);
    // (with no saw over either side, or over both, as asked)
    EXPECT_EQ(UseTask::SweepFreeSide(g, {}, lever, -1), -1);
    EXPECT_EQ(UseTask::SweepFreeSide(g, {Rf15Saw(1447, 30, 0), Rf15Saw(1500, 30, 0)}, lever, -1), -1);
}

// AO, saving them: a saw over a follower's way that never rests, behind one that rests only as the switch is: the Mudokon is led
// onto the cells between the two first, from the one next to the far saw (RescueTask::PocketBeforeSaw)
TEST(BotRescue, AFollowerIsLedBetweenTwoSawsOfOneSwitchBeforeItIsTurned)
{
    NavInput in = Rf15Floor();
    NavGraph g;
    g.Build(in);
    const std::vector<SweepAt> sweeps{Rf15Saw(1447, 0, 30), Rf15Saw(1523, 30, 0)};
    s32 abeCell = -1;
    s32 mudCell = -1;
    const SweepAt* far = nullptr;
    s32 pastCell = -1;
    ASSERT_TRUE(RescueTask::PocketBeforeSaw(g, sweeps, 1614, 1439, 798, false, abeCell, mudCell, &far, &pastCell));
    EXPECT_EQ(g.Nodes()[abeCell].mX, 1489);
    EXPECT_EQ(g.Nodes()[mudCell].mX, 1514);
    ASSERT_GE(pastCell, 0);
    EXPECT_EQ(g.Nodes()[pastCell].mX, 1439);
    EXPECT_EQ(far, &sweeps[0]);
    // (past the near saw already, the far one is turned at once; with the near one resting either way, or only one saw, none)
    EXPECT_FALSE(RescueTask::PocketBeforeSaw(g, sweeps, 1514, 1439, 798, false, abeCell, mudCell, &far));
    EXPECT_FALSE(RescueTask::PocketBeforeSaw(g, {Rf15Saw(1447, 0, 30), Rf15Saw(1523, 30, 30)}, 1614, 1439, 798, false, abeCell, mudCell, &far));
    EXPECT_FALSE(RescueTask::PocketBeforeSaw(g, {Rf15Saw(1447, 0, 30)}, 1614, 1439, 798, false, abeCell, mudCell, &far));
    // (nor with no room between them for him and it)
    EXPECT_FALSE(RescueTask::PocketBeforeSaw(g, {Rf15Saw(1447, 0, 30), Rf15Saw(1498, 30, 0)}, 1614, 1439, 798, false, abeCell, mudCell, &far));
}

// AO, saving them: a lever that turns a saw's switch through a timer that turns another switch too is no way to turn the saw where
// that other switch shuts a wall between the Mudokon and the saw (RescueTask::TimedFlipShuts)
TEST(BotRescue, ATimersLeverThatShutsAWallOnTheFollowersWayIsNoWayToTurnASaw)
{
    NavInput in = Rf15Floor();
    NavGraph g;
    g.Build(in);
    World world;
    Entity to13 = MakeEntity(EntityKind::eSwitchLogic, 15008, 1556, 726, 1580, 750);
    to13.mSwitch = 13;
    to13.mInputs[0] = 12;
    to13.mHoldOnly = true;
    Entity to14 = to13;
    to14.mId ^= 1u << 28;
    to14.mSwitch = 14;
    world.mEntities = {to13, to14};
    world.mSwitches[13] = 1;
    // (the wall of sw13 at 1572, off now: between #15005 at 1614 and the saw of 1537, it would come on)
    EXPECT_TRUE(RescueTask::TimedFlipShuts(g, world, 12, 14, 1614, 1535, 798, false));
    // (behind it, led on past the wall: no matter)
    EXPECT_FALSE(RescueTask::TimedFlipShuts(g, world, 12, 14, 1514, 1460, 798, false));
    // (a switch of the saw only: none)
    world.mEntities = {to14};
    EXPECT_FALSE(RescueTask::TimedFlipShuts(g, world, 12, 14, 1614, 1535, 798, false));
}

// AO, saving them: a follower's way through a wall of a switch that a saw nearer the Mudokon never rests at, with a lever of that
// switch (a timer's) between the saw and the wall: the switch is wanted the other way, for the saw (Domain::TurnedOnTheWay)
TEST(BotDomain, AnAoWallSwitchASawBeforeItNeverRestsAtIsWantedTheOtherWay)
{
    NavInput in = Rf15Floor();
    NavGraph g;
    g.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 15009, 1453, 796, 1525, 820);
    lever.mSwitch = 12;
    lever.mOp = 2;
    Entity to14 = MakeEntity(EntityKind::eSwitchLogic, 15008, 1556, 726, 1580, 750);
    to14.mSwitch = 14;
    to14.mInputs[0] = 12;
    to14.mHoldOnly = true;
    world.mEntities = {lever, to14};
    // (sw14 off: the saw of 1537 rests 30, and none with sw14 on, which the wall of 1437 wants)
    world.mSweeps = {Rf15Saw(1447, 0, 30), Rf15Saw(1523, 30, 0)};
    EXPECT_TRUE(Domain::TurnedOnTheWay(g, world, 1614, 798, false, 1464, 14, 1));
    // (as it is, the way it wants it: kept)
    EXPECT_FALSE(Domain::TurnedOnTheWay(g, world, 1614, 798, false, 1464, 14, 0));
    // (sw14 on now: the same saw by its rest the other way)
    world.mSwitches[14] = 1;
    world.mSweeps = {Rf15Saw(1447, 30, 0), Rf15Saw(1523, 0, 30)};
    EXPECT_TRUE(Domain::TurnedOnTheWay(g, world, 1614, 798, false, 1464, 14, 1));
    // (no lever between the saw and the wall: kept)
    world.mEntities = {to14};
    EXPECT_FALSE(Domain::TurnedOnTheWay(g, world, 1614, 798, false, 1464, 14, 1));
}
// A ledge over a floor: its right end drops onto the floor; its left end onto the floor too where that floor is under it
// (lowX1 400), else onto nothing. Whether there is another way than the right end's fall by the ways of a Mudokon led.
static bool LedgeFallHasAnotherWayForThem(s32 lowX1)
{
    ::Bot::Bot bot;
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(600, 100, 900, 100, 0));
    in.mLines.push_back(Line(lowX1, 200, 1400, 200, 0));
    BotTestAccess::Set(bot, in, true, 700, 100);
    const NavGraph& g = bot.Nav();
    const s32 end = NodeNear(g, 890, 100);
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        const NavEdge& e = g.Edges()[i];
        if (e.mFrom == end && e.mKind == EdgeKind::eFall && g.Nodes()[e.mTo].mY > 150)
        {
            return BotTestAccess::OtherWayThan(bot, static_cast<s32>(i), true);
        }
    }
    ADD_FAILURE() << "no fall off the ledge's right end";
    return false;
}

TEST(BotAoSaves, DeathsOnTheOnlyFallTheOnesHeLeadsHaveDoNotRuleItOut)
{
    // (the Rupture Farms return's path 4: the fall 2588,675->2538,774, with a hop and a hoist down beside it that are his only)
    EXPECT_FALSE(LedgeFallHasAnotherWayForThem(800));
    EXPECT_TRUE(LedgeFallHasAnotherWayForThem(400));
    using A = BotTestAccess;
    // AO, saving them, one following him, their fall with no other way of theirs: kept, though he has another way
    EXPECT_FALSE(A::DeathsMayBanBy(false, true, true, true, true, false));
    // with another way of theirs, ruled out as before
    EXPECT_TRUE(A::DeathsMayBanBy(false, true, true, true, true, true));
    // no one following, not saving them, AE, or a way that is his only (a hop): his own other way is enough, as before
    EXPECT_TRUE(A::DeathsMayBanBy(false, true, false, true, true, false));
    EXPECT_TRUE(A::DeathsMayBanBy(false, false, true, true, true, false));
    EXPECT_TRUE(A::DeathsMayBanBy(true, true, true, true, true, false));
    EXPECT_TRUE(A::DeathsMayBanBy(false, true, true, false, true, false));
    // and never with no other way for him
    EXPECT_FALSE(A::DeathsMayBanBy(false, false, false, false, false, false));
}

TEST(BotAoSaves, ARescueGivenUpForKillingHimIsTriedOnceMoreOnComingBackIntoItsPath)
{
    std::map<s32, std::set<std::string>> giveUps;
    giveUps[25004].insert("Rescue Mudokon#5006 via BirdPortal#3006");
    std::set<std::string> retried;
    // not in another path
    EXPECT_TRUE(BotTestAccess::DeathGiveUpsAgain(giveUps, retried, 25008).empty());
    // back in its own: once
    const std::vector<std::string> again = BotTestAccess::DeathGiveUpsAgain(giveUps, retried, 25004);
    ASSERT_EQ(again.size(), 1u);
    EXPECT_EQ(again[0], "Rescue Mudokon#5006 via BirdPortal#3006");
    EXPECT_TRUE(BotTestAccess::DeathGiveUpsAgain(giveUps, retried, 25004).empty());
}

TEST(BotPlan, APlanThatGoesOneWayAwayFromASaveAtHandComesAfterIt)
{
    // B is one step from where he is; C's plan drops one way to where B can't be come back for
    const u32 kAt = Key::kRegion;
    const u32 kB = Key::Mud(4004);
    const u32 kC = Key::Mud(1005);
    std::vector<Goap::Action> actions = {
        Act("rescue B", {{kAt, 1}}, {{kB, 1}}, 2077),
        Act("drop", {{kAt, 1}}, {{kAt, 3}}),
        Act("rescue C", {{kAt, 3}}, {{kC, 1}}, 1640),
        Act("exit 3", {{kAt, 3}}, {{Key::kExited, 1}}),
    };
    Goap::State start;
    start.Set(kAt, 1);
    const Goap::Plan b = Goap::Planner::Find(start, {{kB, 1}}, actions);
    const Goap::Plan c = Goap::Planner::Find(start, {{kC, 1}}, actions);
    ASSERT_TRUE(b.mFound);
    ASSERT_TRUE(c.mFound);
    ASSERT_LT(c.mCost, b.mCost);
    // (no switch to it: not a strand of StrandsSaves, as before)
    EXPECT_FALSE(Domain::StrandsSaves(start, c, actions, {{{kB, 1}}}));
    EXPECT_TRUE(Domain::LeavesAtHand(start, c, actions, {{{kB, 1}}}));
    EXPECT_FALSE(Domain::LeavesAtHand(start, b, actions, {{{kC, 1}}}));
    // B first, the dearer
    using Tiers = ::Bot::Bot::SaveGoalTiers;
    Tiers tb;
    tb.mCost = b.mCost;
    Tiers tc;
    tc.mLeavesAtHand = true;
    tc.mCost = c.mCost;
    EXPECT_TRUE(::Bot::Bot::SaveGoalBefore(tb, tc));
    EXPECT_FALSE(::Bot::Bot::SaveGoalBefore(tc, tb));
    // below a switch strand: one that leaves a save at hand before one that strands a save behind a door
    Tiers ts;
    ts.mStrandsSaves = true;
    EXPECT_TRUE(::Bot::Bot::SaveGoalBefore(tc, ts));
    // B not at hand, a lever first: left to the planner's costs, as before
    std::vector<Goap::Action> lever = actions;
    lever[0].mPre.push_back({1400, 1});
    lever.push_back(Act("lever", {{kAt, 1}}, {{1400, 1}}));
    EXPECT_FALSE(Domain::LeavesAtHand(start, Goap::Planner::Find(start, {{kC, 1}}, lever), lever, {{{kB, 1}}}));
}

// AO: a Slig awake walking its floor under a ledge of its own screen is thrown at from a shadow on that ledge, down onto its
// beat, and he stays on the screen (the Rupture Farms return's path 16, Slig#9010 walking 3351..3549,797 under the ledge of 695
// with the shadows of 3537..3587: "Wait for the Slig below you to walk to the left then toss a grenade down"). Not from a cell of
// the ledge out of the shadow, where it and any on the ledge see him.
TEST(BotGrenadeTargets, AnAoSligUnderALedgeOfItsScreenIsThrownAtFromAShadowOnTheLedge)
{
    NavInput in;
    in.mIsAe = false;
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


// AO, saving them: the Slig he is in holds its fire at one on a floor below while it is still coming down onto it: from the air
// the Mudokons of that floor are not in the line as AoMudInLine has it, and the shot takes them. The Rupture Farms return's path
// 16: Slig#9018 down off the boom machine's ledge at 3545,1179, at Slig#10002 asleep at 3412,1276, #10005 at 3464 between.
TEST(BotTasks, AnAoSligTakenOverHoldsItsFireTillItHasComeDownOntoTheFloor)
{
    SligAt me;
    me.mX = 3545;
    me.mY = 1233;
    me.mMotion = 7;
    me.mPossessed = true;
    me.mFacingLeft = true;
    EXPECT_TRUE(ClearSligTask::AoLanding(me, 1276));
    me.mY = 1276;
    EXPECT_FALSE(ClearSligTask::AoLanding(me, 1276));
    // (stood on a floor of its own a little off the other's: as before)
    me.mY = 1250;
    me.mMotion = 0;
    EXPECT_FALSE(ClearSligTask::AoLanding(me, 1276));
}


TEST(BotTasks, AGrenadeLooksForASpawnersSligOnTheFloorItDropsOnto)
{
    SpawnedSligWorld w;
    MakeSpawnedSligWorld(w, true, false, false);
    EXPECT_EQ(GrenadeSligTask::LiveFloorY(w.in, w.world, w.world.mEntities[1]), 1174);
    // (not let out: where the map has it)
    SpawnedSligWorld shut;
    MakeSpawnedSligWorld(shut, false, false, false);
    EXPECT_EQ(GrenadeSligTask::LiveFloorY(shut.in, shut.world, shut.world.mEntities[1]), 1083);
}


// A room of one floor, 3350..3676 at 1276 (cells 3362..3662), Mudokon#9 at 3462 by a mine whose middle is at mineX
static Domain AoSmallBlastRoom(NavGraph& g, World& world, s32 left, s32 mineX)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mLines.push_back(Line(left, 1276, 3676, 1276, 0));
    NavFeature mine = Feature(FeatureKind::eHazard, mineX - 12, 1256, mineX + 12, 1280);
    mine.mSwitch = World::HazardSwitch(20);
    in.mFeatures.push_back(mine);
    g.Build(in);
    Entity m = MakeEntity(EntityKind::eMine, 20, mineX - 12, 1256, mineX + 12, 1280);
    m.mSwitch = World::HazardSwitch(20);
    world.mEntities.insert(world.mEntities.begin(), m);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 9, 3450, 1236, 3474, 1276));
    world.mRocks = 2;
    return Domain::Build(g, world, g.NodeAt(3612, 1276, false), nullptr, false, true);
}

static const Goap::Action* AsideOf(const Domain& d)
{
    for (const Goap::Action& a : d.mActions)
    {
        if (d.mSteps[a.mTag].mKind == StepKind::eMudAside)
        {
            return &a;
        }
    }
    return nullptr;
}

// AO, saving them: in a room with no cell out of a mine's reach by the usual margin, the Mudokon is led to the cell it rests
// out of the reach from: a cell behind him on its side (the Rupture Farms return's path 16, #10005 by Mine#10011 led to the
// wall cell 3362, stopped at 3387, 126 off the mine: the blast took none). Not past the mine, nor when that rest is inside.
TEST(BotAoLead, AMudokonByAMineInASmallRoomIsLedToTheWallCell)
{
    NavGraph g;
    World world;
    const Domain d = AoSmallBlastRoom(g, world, 3350, 3513);
    const Goap::Action* aside = AsideOf(d);
    ASSERT_NE(aside, nullptr) << d.Text();
    EXPECT_EQ(g.Nodes()[d.mSteps[aside->mTag].mEdge].mX, 3362);

    // (one cell less of room: it rests at 3412, 101 off the mine, in its reach; and right of it is past the mine)
    NavGraph g2;
    World world2;
    const Domain d2 = AoSmallBlastRoom(g2, world2, 3375, 3513);
    const Goap::Action* none = AsideOf(d2);
    EXPECT_EQ(none, nullptr) << g2.Nodes()[d2.mSteps[none ? none->mTag : 0].mEdge].mX;
}

// AO, saving them: a word to a Slig asleep on its screen wakes it, and it shoots: leading a Mudokon out of a blast there needs
// the Slig dead first (the Rupture Farms return's path 16: #10005's hello woke Slig#10002, Abe and #10005 shot)
TEST(BotAoLead, AnAsideOnAScreenWithASligAsleepNeedsItDeadFirst)
{
    NavGraph g;
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 30, 3400, 1240, 3424, 1276);
    slig.mState = 1;
    world.mEntities.push_back(slig);
    const Domain d = AoSmallBlastRoom(g, world, 3350, 3513);
    bool any = false;
    for (const Goap::Action& a : d.mActions)
    {
        if (d.mSteps[a.mTag].mKind == StepKind::eMudAside)
        {
            any = true;
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(30), 2}), a.mPre.end()) << a.mName;
        }
    }
    EXPECT_TRUE(any) << d.Text();

    // (one awake is not woken by it)
    NavGraph g2;
    World world2;
    slig.mState = 0;
    world2.mEntities.push_back(slig);
    const Domain d2 = AoSmallBlastRoom(g2, world2, 3350, 3513);
    const Goap::Action* aside = AsideOf(d2);
    ASSERT_NE(aside, nullptr) << d2.Text();
    EXPECT_EQ(std::find(aside->mPre.begin(), aside->mPre.end(), Goap::Fact{Key::Mud(30), 2}), aside->mPre.end()) << aside->mName;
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


// AO: with no grenade, grenades are fetched from a path an exit leads into from which a boom machine of the level is had, and
// carried back: the Rupture Farms return's path 16, whose only boom machine is past the drop it is wanted for, and path 20's
// boom machine three paths off by way of path 18. Not with one in hand, nor where the level's throwable is rocks.
TEST(BotDomain, GrenadesAreFetchedFromABoomMachineSomePathsOffInAo)
{
    NavInput in;
    in.mIsAe = false;
    in.mPath = 16;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(230, 100, 520, 100, 0));
    NavFeature exit = Feature(FeatureKind::ePathExit, 530, 160, 700, 280);
    exit.mAnyScale = true;
    exit.mDestPath = 18;
    exit.mDestLevel = 3;
    in.mFeatures.push_back(exit);
    NavGraph g;
    g.Build(in);
    World world;
    world.mRingLevel = 3;
    const auto fetches = [&](const Domain& d, s32* cost)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eGrenadeFetch)
            {
                n++;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kRocks, 1}), a.mEffects.end());
                EXPECT_EQ(d.mSteps[a.mTag].mOther, 18u);
                *cost = a.mCost;
            }
        }
        return n;
    };
    s32 cost = 0;
    EXPECT_EQ(fetches(Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr), &cost), 0);
    world.mGrenadePaths[18] = 3;
    const Domain d = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr);
    ASSERT_EQ(fetches(d, &cost), 1) << d.Text();
    EXPECT_EQ(cost, 3 * Domain::kGrenadeFetchCost);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::kRocks, 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << d.Text();
    EXPECT_EQ(d.mSteps[d.mActions[plan.mSteps.back()].mTag].mKind, StepKind::eGrenadeFetch);
    // (one in hand already, or rocks for the level's throwable: none)
    world.mRocks = 1;
    EXPECT_EQ(fetches(Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr), &cost), 0);
    world.mRocks = 0;
    world.mRealRocks = true;
    EXPECT_EQ(fetches(Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr), &cost), 0);
}

// AO: the level's paths walked for a grenade errand: the Rupture Farms return's 15, 16, 18, 19 and 20 (boom machines in 15, 16 and
// 20). From 16 by way of 18 the nearest is 20, three paths off; by way of 15, 15 itself. With 15 and 16 left out (dry), the
// errand goes 16 -> 18 -> 19 -> 20, stocks up in 20, and comes back 20 -> 19 -> 18 -> 16.
// AO: a grenade errand comes back in where the way back from the boom machine comes in, not always by the exit he left by: the
// Rupture Farms return's path 16, out west into path 18, back from 18 at its east end (camera 7), past a drop he can't go back up.
// The plan's fetch gives the region of a way out on that camera.
TEST(BotDomain, AGrenadeErrandComesBackInWhereTheWayBackComesIn)
{
    // (his way out west at cell 3 on camera 1, the east one at cell 40 on camera 7)
    const std::vector<std::pair<s32, s32>> ways{{3, 1}, {40, 7}};
    EXPECT_EQ(Domain::GrenadeLanding(3, 1, ways, {7}), 40);
    EXPECT_EQ(Domain::GrenadeLanding(3, 1, ways, {1}), 3);
    // (not known: by his own; a camera with no way out: none)
    EXPECT_EQ(Domain::GrenadeLanding(3, 1, ways, {}), 3);
    EXPECT_EQ(Domain::GrenadeLanding(3, 1, ways, {5}), -1);
}

TEST(BotLevel, AGrenadeErrandGoesThroughTheLevelToTheNearestBoomMachineAndBack)
{
    std::vector<PathSummary> paths(6);
    paths[0].mPath = 15;
    paths[0].mExits = {{3, 16}};
    paths[0].mBoomMachines = 2;
    paths[1].mPath = 16;
    paths[1].mExits = {{3, 15}, {3, 18}};
    paths[1].mBoomMachines = 1;
    paths[2].mPath = 18;
    paths[2].mExits = {{3, 16}, {3, 19}, {3, 1}};
    paths[3].mPath = 19;
    paths[3].mExits = {{3, 18}, {3, 20}};
    paths[4].mPath = 20;
    paths[4].mExits = {{3, 19}};
    paths[4].mBoomMachines = 1;
    paths[5].mPath = 1;
    paths[5].mExits = {{3, 18}, {4, 1}};
    LevelGraph level;
    level.Build(3, paths);
    EXPECT_EQ(level.GrenadeHops(16, 18), 3);
    EXPECT_EQ(level.GrenadeHops(16, 15), 1);
    EXPECT_EQ(level.GrenadeHops(18, 19), 2);
    EXPECT_EQ(level.GrenadeHops(19, 18), 2);
    EXPECT_EQ(level.GrenadeHops(16, 18, {20}), -1);
    EXPECT_EQ(level.NearestGrenades(18), 16);
    EXPECT_EQ(level.NearestGrenades(18, {15, 16}), 20);
    EXPECT_EQ(level.NextHop(16, 20), 18);
    EXPECT_EQ(level.NextHop(20, 16), 19);
    EXPECT_EQ(level.NextHop(19, 20), 20);
    EXPECT_EQ(level.NextHop(16, 16), -1);
    const std::map<s32, s32> from16 = ::Bot::Bot::GrenadePaths(level, 16, {15, 18});
    EXPECT_EQ(from16.at(15), 1);
    EXPECT_EQ(from16.at(18), 3);
    // the errand from 16: on with none, a machine of its own left alone in a path gone dry
    const std::set<s32> dry{15, 16};
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 18, 16, false, false, dry), 19);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 19, 16, false, false, dry), 20);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 20, 16, false, true, dry), -1);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 20, 16, true, true, dry), 19);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 19, 16, true, false, dry), 18);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 18, 16, true, false, dry), 16);
    // (and with none left anywhere: no way on)
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 18, 16, false, false, {15, 16, 20}), -1);
    // where it comes back in: by 18 from 20's (camera 7), by 15 from 15's own (camera 1)
    std::vector<PathSummary> withCams = paths;
    withCams[2].mEntryCameras[16] = {7};
    withCams[0].mEntryCameras[16] = {1};
    LevelGraph cams;
    cams.Build(3, withCams);
    EXPECT_EQ(cams.GrenadesVia(16, 18), 20);
    EXPECT_EQ(cams.GrenadeBackCameras(16, 18), (std::set<s32>{7}));
    EXPECT_EQ(cams.GrenadeBackCameras(16, 15), (std::set<s32>{1}));
    EXPECT_TRUE(cams.GrenadeBackCameras(16, 15, {15}).empty());
    // (nor back into the path it is for after that one's own machine: left out of the plan's, GrenadePaths as from 16)
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 18, 16, false, false, {15}), 19);
    EXPECT_EQ(level.NearestGrenades(18, {15}, {16}), 20);
    EXPECT_EQ(level.WithMudokons(), (std::set<s32>{}));
}

// AO: a grenade errand doesn't go into a path with Mudokons he has not been in yet: its rescues come first, as the run comes to it (the
// Rupture Farms return's path 15, gone into from 16 for its boom machines: 5 of its Mudokons lost; Rupture Farms' path 16 from 15).
// Paths been in, or with none, are gone into; here and the path it is for are never left out.
TEST(BotLevel, AGrenadeErrandLeavesOutPathsWithMudokonsNotYetBeenIn)
{
    EXPECT_EQ(::Bot::Bot::GrenadeNoStock({15, 16, 18, 19}, {16, 18, 19}, 16, 16), (std::set<s32>{15}));
    EXPECT_EQ(::Bot::Bot::GrenadeNoStock({15, 16, 18, 19}, {18}, 18, 16), (std::set<s32>{15, 19}));
    EXPECT_TRUE(::Bot::Bot::GrenadeNoStock({15}, {15}, 16, 16).empty());
}



// AO, saving them: the bottom row of RuptureFarms' return path 7 as its map has it. The floor of 3312..3687,1275 with Slig#6008
// walking 3451..3551 and three mines at its east end, the next screen's floor from 4336 past them, the screen before's to 2663. `shade` puts a shadow over
// x1..x2 of that floor (0: none).
static Domain AoBeatFloorDomain(bool slig, bool asleep, s32 shadeX1 = 0, s32 shadeX2 = 0, NavGraph* graph = nullptr, bool pair = false)
{
    NavInput in;
    in.mIsAe = false;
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

// AO: a running jump that catches a ledge on its way down to the floor under it is let go of, onto that floor, not climbed. RuptureFarms'
// return path 7, back west from 4361 over the mines to 3612,1275: it caught the end of the ledge of 3587,1178, he climbed up, and the
// place of the moving bomb there shut him in for good.
TEST(BotGoTo, AnAoRunJumpThatCatchesALedgeOverItsFloorIsLetGoOf)
{
    NavGraph g;
    AoBeatFloorDomain(false, false, 0, 0, &g);
    const NavEdge* back = FindEdge(g, g.NodeAt(4361, 1274, false), g.NodeAt(3612, 1275, false), EdgeKind::eRunJump);
    ASSERT_NE(back, nullptr);
    EXPECT_TRUE(GoToTask::LetsGoAfterJump(g, *back, 3587, 1177));
    // (over a mine of that floor, or level with its landing: not)
    EXPECT_FALSE(GoToTask::LetsGoAfterJump(g, *back, 3663, 1177));
    EXPECT_FALSE(GoToTask::LetsGoAfterJump(g, *back, 3587, 1260));
    // (not a hop's, which NavGraph's mHung has; nor AE)
    NavEdge hop = *back;
    hop.mKind = EdgeKind::eHop;
    EXPECT_FALSE(GoToTask::LetsGoAfterJump(g, hop, 3587, 1177));
}

// RFR8: the hello cell where the other Mudokon isn't the nearest is one he can get to from where he is, and a rescue that fails for
// another Mudokon nearer to him wherever he can talk from doesn't count toward giving it up for good (until that one is rescued)
TEST(BotAoSaves, TheHelloCellPastTheOtherMudokonIsOneHeCanGetTo)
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
    const s32 cell = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 4);
    ASSERT_GE(cell, 0);
    // every cell got to: that cell, as before
    std::vector<char> got(g.Nodes().size(), 1);
    EXPECT_EQ(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 4, &got), cell);
    // that cell not got to from where he is: no cell to talk from
    got[cell] = 0;
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 4, &got), 0);
    // its failure: not toward giving the rescue up for good, AO saving them; any other failure is
    EXPECT_FALSE(::Bot::Bot::CountsTowardGivingUp(false, true, ::Bot::FailFlag::kOtherMudNearer));
    EXPECT_TRUE(::Bot::Bot::CountsTowardGivingUp(false, true, 0));
    EXPECT_TRUE(::Bot::Bot::CountsTowardGivingUp(false, true, ::Bot::FailFlag::kLiftAway));
    EXPECT_TRUE(::Bot::Bot::CountsTowardGivingUp(true, true, ::Bot::FailFlag::kOtherMudNearer));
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

// AO save_all: a Slig past a wall down to the Mudokon's floor can't come at Abe there nor see him: no Slig to hide from on the
// way to the Mudokon. The Rupture Farms return's path 15: the Slig at 4393,315 past the wall of 5449, #4005 at 5686,317; he
// went off the floor and back twelve times and gave the rescue up.
TEST(BotAoSaves, ASligPastAWallIsNoSligToHideFromOnTheMudokonsFloor)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(4200, 317, 5882, 317, 0));
    NavGraph open;
    open.Build(in);
    in.mLines.push_back(Line(5449, 219, 5449, 462, 1));
    NavGraph walled;
    walled.Build(in);
    SligAt slig;
    slig.mX = 4393;
    slig.mY = 315;
    EXPECT_TRUE(RecruitTask::SligWalledOff(walled, slig, 5686, 317));
    EXPECT_FALSE(RecruitTask::SligWalledOff(open, slig, 5686, 317));
    // on the Mudokon's side of it: as before
    slig.mX = 5800;
    EXPECT_FALSE(RecruitTask::SligWalledOff(walled, slig, 5686, 317));
    // a wall up off the floor, under which it walks: no wall to it
    NavInput high = in;
    high.mLines.back() = Line(5449, 100, 5449, 200, 1);
    NavGraph over;
    over.Build(high);
    slig.mX = 4393;
    EXPECT_FALSE(RecruitTask::SligWalledOff(over, slig, 5686, 317));
}

// AO: a Slig taken over says "look out" at the end of its speak motion (18), only with the speak key still held then: the keys
// are held for as long as it is in it after the look-out, not two frames. The Stock Yards' path 2: no look-out was ever said,
// #8011 and #8013 never ducked, and the Slig they were waited out for beat #8011 to death.
TEST(BotTasks, AoASligsLookOutIsHeldThroughItsSpeakMotion)
{
    // in the speak motion just after it: held
    EXPECT_TRUE(ClearSligTask::LookOutHeld(18, 87674, 87672));
    EXPECT_TRUE(ClearSligTask::LookOutHeld(18, 87676, 87672));
    // out of it (it said it, or stood): let go
    EXPECT_FALSE(ClearSligTask::LookOutHeld(0, 87676, 87672));
    EXPECT_FALSE(ClearSligTask::LookOutHeld(27, 87676, 87672));
    // no look-out lately: nothing to hold
    EXPECT_FALSE(ClearSligTask::LookOutHeld(18, 87674, -100000));
    EXPECT_FALSE(ClearSligTask::LookOutHeld(18, 87774, 87672));
}

// The world view reads what the game had said (its GameSpeak buffer), not what the bot pressed: each word once, with the frame
// it was read at; a restore to an earlier frame lets go of what was read after it, so the list is as on a run that never went on.
TEST(BotEffects, TheWorldReadsTheWordsSaidAndARestoreLetsGoOfLaterOnes)
{
    World world;
    Word events[32] = {};
    for (Word& w : events)
    {
        w = Word::eNone;
    }
    world.NoteSpeech(100, 3, events);
    EXPECT_TRUE(world.mSaid.empty());
    // a look-out pushed at 4, then the game's "nothing" after 60 frames at 5
    events[4] = Word::eSligLookOut;
    world.NoteSpeech(101, 4, events);
    ASSERT_EQ(world.mSaid.size(), 1u);
    EXPECT_EQ(world.mSaid[0].mWord, Word::eSligLookOut);
    EXPECT_EQ(world.mSaid[0].mFrame, 101u);
    world.NoteSpeech(161, 5, events);
    EXPECT_EQ(world.mSaid.size(), 1u);
    EXPECT_TRUE(world.SaidSince(100, Word::eSligLookOut));
    EXPECT_FALSE(world.SaidSince(102, Word::eSligLookOut));
    EXPECT_TRUE(world.SaidSince(100, Word::eNone, Speaker::eSlig));
    EXPECT_FALSE(world.SaidSince(100, Word::eNone, Speaker::eAbe));
    // two in one frame, round the end of the buffer
    events[31] = Word::eHello;
    events[0] = Word::eFollowMe;
    world.mSpeechIndex = 30;
    world.NoteSpeech(170, 0, events);
    ASSERT_EQ(world.mSaid.size(), 3u);
    EXPECT_EQ(world.mSaid[1].mWord, Word::eHello);
    EXPECT_EQ(world.mSaid[2].mWord, Word::eFollowMe);
    // back to frame 120 (a restore): what was read after it is gone, and nothing is taken as said by the jump of the index
    world.NoteSpeech(120, 4, events);
    ASSERT_EQ(world.mSaid.size(), 1u);
    EXPECT_EQ(world.mSaid[0].mFrame, 101u);
    world.NoteSpeech(121, 4, events);
    EXPECT_EQ(world.mSaid.size(), 1u);
}

// Both games' buffers as words, and who says each
TEST(BotEffects, TheGamesWordsAndWhoSaysThem)
{
    EXPECT_EQ(GameView::WordOf(false, 6), Word::eSligLookOut);
    EXPECT_EQ(GameView::WordOf(false, 24), Word::eSligHereBoy);
    EXPECT_EQ(GameView::WordOf(false, 9), Word::eHello);
    EXPECT_EQ(GameView::WordOf(false, 10), Word::eFollowMe);
    EXPECT_EQ(GameView::WordOf(false, -1), Word::eNone);
    EXPECT_EQ(GameView::WordOf(true, 28), Word::eSligHereBoy);
    EXPECT_EQ(GameView::WordOf(true, 21), Word::eWork);
    EXPECT_EQ(GameView::WordOf(true, 36), Word::eGlukkonHey);
    EXPECT_EQ(GameView::WordOf(true, 50), Word::eParamite);
    EXPECT_EQ(SpeakerOf(Word::eSligLookOut), Speaker::eSlig);
    EXPECT_EQ(SpeakerOf(Word::eSorry), Speaker::eAbe);
    EXPECT_EQ(SpeakerOf(Word::eGlukkonWhat), Speaker::eGlukkon);
    EXPECT_EQ(SpeakerOf(Word::eOther), Speaker::eNone);
    // the keys: 3 is wait in both games (AO's by its shoulder button and crouch, Input.cpp), 4 AO's anger and AE's work; AE's
    // Abe's 5 is a slap. A full run's 34 "anger" failures were all Bot::SpeakWait's key 3, which AO says as wait.
    Word w = Word::eNone;
    EXPECT_TRUE(EffectCheck::KeyWord(false, Speaker::eAbe, Btn::eSpeak3, w));
    EXPECT_EQ(w, Word::eWait);
    EXPECT_TRUE(EffectCheck::KeyWord(false, Speaker::eAbe, Btn::eSpeak4, w));
    EXPECT_EQ(w, Word::eAnger);
    EXPECT_TRUE(EffectCheck::KeyWord(true, Speaker::eAbe, Btn::eSpeak3, w));
    EXPECT_EQ(w, Word::eWait);
    EXPECT_TRUE(EffectCheck::KeyWord(true, Speaker::eAbe, Btn::eSpeak4, w));
    EXPECT_EQ(w, Word::eWork);
    // AO's Slig: 3 "get 'im", 4 "freeze"; AE's the other way round
    EXPECT_TRUE(EffectCheck::KeyWord(false, Speaker::eSlig, Btn::eSpeak3, w));
    EXPECT_EQ(w, Word::eSligGetEm);
    EXPECT_TRUE(EffectCheck::KeyWord(true, Speaker::eSlig, Btn::eSpeak3, w));
    EXPECT_EQ(w, Word::eSligFreeze);
    EXPECT_FALSE(EffectCheck::KeyWord(true, Speaker::eAbe, Btn::eSpeak5, w));
    EXPECT_TRUE(EffectCheck::KeyWord(false, Speaker::eSlig, Btn::eSpeak7, w));
    EXPECT_EQ(w, Word::eSligLookOut);
    EXPECT_TRUE(EffectCheck::KeyWord(true, Speaker::eGlukkon, Btn::eSpeak4, w));
    EXPECT_EQ(w, Word::eGlukkonDoIt);
    EXPECT_FALSE(EffectCheck::KeyWord(false, Speaker::eNone, Btn::eSpeak1, w));
    EXPECT_FALSE(EffectCheck::KeyWord(false, Speaker::eAbe, Btn::eRun, w));
}

// AO: a Slig taken over says "look out" only with the key held at the end of its speak motion. Held 2 frames and let go,
// nothing is said: that press is a failed effect once its time is up, not a look-out (the Stock Yards' path 2, where
// helpers tuned the shot round a duck that never happened). Held through it, the word comes and the press is met.
TEST(BotEffects, ASpeakKeyLetGoTooSoonIsAFailedEffectAndOneThatSpeaksIsMet)
{
    World world;
    world.mControlled = Speaker::eSlig;
    Word events[32] = {};
    for (Word& w : events)
    {
        w = Word::eNone;
    }
    world.NoteSpeech(1000, 0, events);
    AbeState abe;
    abe.mValid = true;
    abe.mMove = Move::eIdle;
    EffectCheck check;
    std::vector<Expect> failed;
    // two frames held, then nothing: no word in the buffer
    for (u32 f = 1000; f <= 1000 + 2 + EffectCheck::kSayFrames + 1; f++)
    {
        abe.mFrame = f;
        world.NoteSpeech(f, 0, events);
        check.Frame(false, abe, world, f < 1002 ? static_cast<u32>(Btn::eSpeak7) : 0u, failed);
    }
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eSay);
    EXPECT_EQ(failed[0].mWord, Word::eSligLookOut);
    EXPECT_EQ(failed[0].mSpeaker, Speaker::eSlig);
    EXPECT_EQ(failed[0].mPressed, 1000u);
    EXPECT_EQ(failed[0].mHeld, 1001u);
    EXPECT_EQ(check.mFailed, 1);
    // held again and again (a frame at a time, as a task asks each frame) and the Slig says it at the end of its motion
    failed.clear();
    for (u32 f = 2000; f < 2030; f++)
    {
        abe.mFrame = f;
        if (f == 2012)
        {
            events[1] = Word::eSligLookOut;
        }
        world.NoteSpeech(f, f >= 2012 ? 1 : 0, events);
        check.Frame(false, abe, world, f < 2011 && f % 2 == 0 ? static_cast<u32>(Btn::eSpeak7) : 0u, failed);
    }
    EXPECT_TRUE(failed.empty());
    EXPECT_EQ(check.mMet, 1);
    EXPECT_TRUE(check.Open().empty());
    // a press undone by a restore (the frame goes back) is not a failure
    abe.mFrame = 3000;
    check.Frame(false, abe, world, Btn::eSpeak7, failed);
    abe.mFrame = 2500;
    check.Frame(false, abe, world, 0, failed);
    EXPECT_TRUE(check.Open().empty());
    EXPECT_TRUE(failed.empty());
}

// A lever pull is seen by its switch: action at a lever whose switch stays as it was is a failed effect, one that changes it met
TEST(BotEffects, ALeverPullIsSeenByItsSwitch)
{
    World world;
    world.mControlled = Speaker::eAbe;
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 3004;
    lever.mX1 = 500;
    lever.mX2 = 525;
    lever.mY1 = 80;
    lever.mY2 = 100;
    lever.mSwitch = 12;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    AbeState abe;
    abe.mValid = true;
    abe.mMove = Move::eIdle;
    abe.mX = 490;
    abe.mY = 100;
    abe.mFacingLeft = false;
    ASSERT_NE(EffectCheck::LeverAt(world, abe.mX, abe.mY, false, false), nullptr);
    // facing away from it, two cells off: not at it
    EXPECT_EQ(EffectCheck::LeverAt(world, 440, 100, true, false), nullptr);
    EffectCheck check;
    std::vector<Expect> failed;
    for (u32 f = 10; f < 10 + EffectCheck::kLeverFrames + 3; f++)
    {
        abe.mFrame = f;
        check.Frame(false, abe, world, f == 10 ? static_cast<u32>(Btn::eAction) : 0u, failed);
    }
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eLever);
    EXPECT_EQ(failed[0].mEntity, 3004u);
    failed.clear();
    for (u32 f = 200; f < 200 + EffectCheck::kLeverFrames + 3; f++)
    {
        abe.mFrame = f;
        world.mSwitches[12] = f >= 220 ? 1 : 0;
        check.Frame(false, abe, world, f == 200 ? static_cast<u32>(Btn::eAction) : 0u, failed);
    }
    EXPECT_TRUE(failed.empty());
    EXPECT_EQ(check.mMet, 1);
}

class EffectSayHelloTask final : public Task
{
public:
    std::string Name() const override
    {
        return "say hello";
    }
    TaskStep Next(::Bot::Bot&, const std::string&) override
    {
        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
    }
};

// Hellos that the game never had said, three running, fail the task that pressed them, typed (FailWhy::eNoEffect), once: its
// next step is that failure, so what it was for is tried again or planned anew instead of waited for. One or two misses are
// left to the task (it may press again by itself), and one that is said in between starts the count again.
TEST(BotEffects, WordsNotSaidThreeTimesRunningFailTheTaskThatPressedThem)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    BotTestAccess::Set(bot, in, true, 400, 100);
    World& world = BotTestAccess::TheWorld(bot);
    world.mControlled = Speaker::eAbe;
    std::unique_ptr<Task> task = std::make_unique<EffectSayHelloTask>();
    TaskStep step;
    Word events[32] = {};
    for (Word& w : events)
    {
        w = Word::eNone;
    }
    world.NoteSpeech(400, 0, events);
    // a hello every 100 frames (said: the second); the effect counted from frame 500
    s32 index = 0;
    auto run = [&](u32 from, u32 to, bool saySecond)
    {
        for (u32 f = from; f < to; f++)
        {
            if (saySecond && f == 610)
            {
                index = (index + 1) % 32;
                events[index] = Word::eHello;
            }
            world.NoteSpeech(f, index, events);
            BotTestAccess::PressFor(bot, task, f, f % 100 < 3 ? static_cast<u32>(Btn::eSpeak1) : 0u);
        }
    };
    run(500, 800, true);
    // missed at 500 and 700, said at 600 between: one running, no failure
    EXPECT_FALSE(BotTestAccess::TakeEffectFailure(bot, step));
    EXPECT_EQ(bot.Effects().mFailed, 2);
    run(800, 900, false);
    // 700 and 800 missed: two running
    EXPECT_FALSE(BotTestAccess::TakeEffectFailure(bot, step));
    run(900, 900 + 3 + EffectCheck::kSayFrames + 2, false);
    EXPECT_EQ(bot.Effects().mFailed, 4);
    ASSERT_TRUE(BotTestAccess::TakeEffectFailure(bot, step));
    EXPECT_EQ(step.mKind, TaskStep::Kind::eFailed);
    EXPECT_EQ(step.mFail, FailWhy::eNoEffect);
    EXPECT_FALSE(BotTestAccess::TakeEffectFailure(bot, step));
}

// AO, saving them: with "look out" said for real (its key held, LookOutHeld) a Mudokon in the line of the shot is under it from some 45
// to 108 frames after the press (the Rupture Farms return's path 15, #13011). The Slig fires just after they all went down for the
// last look-out; not by a clear spell that began before the look-out, nor once they have been down long after it, nor by frames
// alone for one that is just low.
TEST(BotTasks, AoAShotOverADuckedMudokonWaitsForTheDuck)
{
    const s32 said = 10000;
    // (ClearSligTask's kClearFrames and kDuckBurst)
    const s32 kClear = 4;
    const s32 kBurst = 8;
    // nobody down: no shot
    EXPECT_FALSE(ClearSligTask::AoFireOverDuck(said + 60, said, -1));
    // down at +50: fired from kClearFrames on, within kDuckBurst
    EXPECT_FALSE(ClearSligTask::AoFireOverDuck(said + 50 + kClear - 1, said, said + 50));
    EXPECT_TRUE(ClearSligTask::AoFireOverDuck(said + 50 + kClear, said, said + 50));
    EXPECT_FALSE(ClearSligTask::AoFireOverDuck(said + 50 + kClear + kBurst, said, said + 50));
    // a duck that began before the look-out (the end of an earlier one): no shot in the window
    EXPECT_FALSE(ClearSligTask::AoFireOverDuck(said + 10, said, said - 20));
    // down for the look-out and still down long after it: no shot
    EXPECT_FALSE(ClearSligTask::AoFireOverDuck(said + 50 + 240, said, said + 50));
    // low since before the look-out, however long: never fired at by frames alone (the duck has to be seen, AoLineDucking)
    EXPECT_FALSE(ClearSligTask::AoFireOverDuck(said + 100, said, said - 50));
    EXPECT_FALSE(ClearSligTask::AoFireOverDuck(said - 50 + 2 * ClearSligTask::kLookOutWait + ClearSligTask::kDuckEnd, said, said - 50));
    // the next look-out comes only once they are up again
    EXPECT_GT(ClearSligTask::kLookOutWait, ClearSligTask::kDuckEnd);
    // and the key is held through the speak motion after it (AO's is 18)
    EXPECT_TRUE(ClearSligTask::LookOutHeld(18, said + 3, said));
}

// AO, saving them: a walk into a zone that sets a switch shutting a door (one that starts open) is a crossing of its own that gives
// that switch, so a plan that goes that way shuts the door and is weighed as one that strands what is behind it. The Rupture Farms
// return's path 15: zone 2002 (switch 155) on the only walk from door 9001 to the hoist of 2000; #1005's plan went that way with no
// switch in it, was not put after the others, and #4005, #12009 and #12010 behind the door were left with no way.
TEST(BotPlan, AWalkThroughAZoneThatShutsADoorGivesItsSwitch)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 949, 100, 0));
    NavFeature door = Feature(FeatureKind::eBarrier, 560, 40, 570, 100);
    door.mSolid = true;
    door.mSwitch = 50;
    door.mStartClosed = false;
    in.mFeatures.push_back(door);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 250, 80, 300, 104);
    zone.mSwitch = 50;
    zone.mA = 0;
    in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(in);
    World world;
    // (the cell of the floor nearest x)
    const auto cell = [&g](s32 x)
    {
        s32 best = -1;
        for (std::size_t n = 0; n < g.Nodes().size(); n++)
        {
            const NavNode& node = g.Nodes()[n];
            if (!node.mHalf && std::abs(node.mY - 100) <= 5 && (best < 0 || std::abs(node.mX - x) < std::abs(g.Nodes()[static_cast<std::size_t>(best)].mX - x)))
            {
                best = static_cast<s32>(n);
            }
        }
        return best;
    };
    const s32 abe = cell(450);
    const s32 west = cell(150);
    const s32 east = cell(800);
    if (west < 0 || g.Nodes()[static_cast<std::size_t>(west)].mX > 240)
    {
        std::cerr << g.Text() << std::endl;
    }
    ASSERT_GE(abe, 0);
    ASSERT_GE(west, 0);
    ASSERT_GE(east, 0);
    ASSERT_EQ(Domain::ShuttingZones(g, world).size(), 1u);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const Goap::Fact toWest{Key::kRegion, d.mRegions[west] + 1};
    const Goap::Fact toEast{Key::kRegion, d.mRegions[east] + 1};
    ASSERT_NE(d.mRegions[west], d.mRegions[abe]);
    // the walk west goes into the zone: the plan sets the switch
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {toWest}, d.mActions);
    ASSERT_TRUE(plan.mFound);
    EXPECT_EQ(Goap::Planner::Apply(d.mStart, plan, d.mActions).Get(Key::Switch(50)), 1);
    // and so it strands the way east past the door
    EXPECT_TRUE(Domain::StrandsSaves(d.mStart, plan, d.mActions, {{toEast}}));
    // the switch on already, or a zone that sets it off: nothing to split
    World on;
    on.mSwitches[50] = 1;
    EXPECT_TRUE(Domain::ShuttingZones(g, on).empty());
    in.mFeatures.back().mA = 1;
    NavGraph off;
    off.Build(in);
    EXPECT_TRUE(Domain::ShuttingZones(off, world).empty());
    // a door that starts shut (opened by the switch): the zone shuts nothing
    in.mFeatures.back().mA = 0;
    in.mFeatures.front().mStartClosed = true;
    NavGraph opens;
    opens.Build(in);
    EXPECT_TRUE(Domain::ShuttingZones(opens, world).empty());
}

// AO, saving them: a pair of Sligs that spare each other as the map has them face, not seen yet and two screens off, has no take-over
// in the domain (a guess from that far may be wrong: RuptureFarms' path 16), but the domain says it refused one only for that, and
// built as a guess (World::mFarGuess) it has it. A save with no plan from here gets the way there of that guessed plan as far as it
// goes by this domain's actions: a region to go to, and planned again from there. The Rupture Farms return's path 15: #13011 and
// #14006 had no plan from cam 4, and the one-way trip west went first.
TEST(BotPlan, APairOfSligsTwoScreensOffStillHasAGuessedPlan)
{
    NavInput in = AoInput();
    in.mSaves = true;
    // (his floor, two screens off, is over the end of the ledge over their floor, which he drops onto; a hoist down from that)
    in.mLines.push_back(Line(1300, 594, 2615, 594, 0));
    in.mLines.push_back(Line(465, 694, 1400, 694, 0));
    in.mLines.push_back(Line(240, 796, 615, 796, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 465, 694, 489, 790));
    NavGraph g;
    g.Build(in);
    World world;
    for (const s32 x : {300, 500})
    {
        Entity s = MakeEntity(EntityKind::eSlig, static_cast<u32>(13000 + x / 100), x - 12, 756, x + 12, 796);
        s.mBeatMin = x - 50;
        s.mBeatMax = x + 50;
        s.mInputs[3] = 60;
        s.mOp = x < 400 ? 1 : 0;
        world.mEntities.push_back(s);
    }
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 13011, 388, 756, 412, 796));
    const s32 abe = g.NodeAt(2515, 594, false);
    ASSERT_GE(abe, 0);
    const auto takeOvers = [](const Domain& d)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            n += a.mName.rfind("Take over Slig#", 0) == 0 ? 1 : 0;
        }
        return n;
    };
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    EXPECT_EQ(takeOvers(d), 0);
    EXPECT_TRUE(d.mFarGuessed);
    world.mFarGuess = true;
    const Domain guess = Domain::Build(g, world, abe, nullptr, false, true);
    world.mFarGuess = false;
    EXPECT_GT(takeOvers(guess), 0);
    // a Slig of the pair dead: no plan here, one by the guess, and its way there is a region of this domain nearer them
    const std::vector<Goap::Fact> dead{{Key::Mud(13003), 2}};
    EXPECT_LT(Goap::Planner::Short(d.mStart, dead, d.mActions), 0);
    const Goap::Plan guessed = Goap::Planner::Find(guess.mStart, dead, guess.mActions);
    ASSERT_TRUE(guessed.mFound);
    const std::vector<Goap::Fact> way = Domain::GuessedWay(d.mStart, guessed, guess.mActions, d.mActions);
    if (way.size() != 1u)
    {
        for (const s32 k : guessed.mSteps)
        {
            std::cerr << "GUESSED " << guess.mActions[static_cast<std::size_t>(k)].mName << std::endl;
        }
    }
    ASSERT_EQ(way.size(), 1u);
    EXPECT_EQ(way[0].mKey, static_cast<u32>(Key::kRegion));
    EXPECT_NE(way[0].mValue, d.mStart.Get(Key::kRegion));
    EXPECT_TRUE(Goap::Planner::Find(d.mStart, way, d.mActions).mFound);
    // a guess by this domain's actions all the way: nothing to go by
    const Goap::Plan own = Goap::Planner::Find(guess.mStart, way, guess.mActions);
    ASSERT_TRUE(own.mFound);
    EXPECT_TRUE(Domain::GuessedWay(d.mStart, own, guess.mActions, d.mActions).empty());
    // and a plan by this domain that shuts the way there strands the guessed save, by the guess's actions only
    Goap::State start;
    start.Set(Key::kRegion, 1);
    std::vector<Goap::Action> mine;
    mine.push_back(Goap::Action{});
    mine.back().mName = "Walk into the zone";
    mine.back().mPre = {{Key::kRegion, 1}, {Key::Switch(9), 0}};
    mine.back().mEffects = {{Key::kRegion, 2}, {Key::Switch(9), 1}};
    mine.back().mCost = 10;
    mine.push_back(Goap::Action{});
    mine.back().mName = "Back through the door";
    mine.back().mPre = {{Key::kRegion, 2}, {Key::Switch(9), 0}};
    mine.back().mEffects = {{Key::kRegion, 1}};
    mine.back().mCost = 10;
    std::vector<Goap::Action> guessedActions = mine;
    guessedActions.push_back(Goap::Action{});
    guessedActions.back().mName = "Through the door and take over";
    guessedActions.back().mPre = {{Key::kRegion, 1}, {Key::Switch(9), 0}};
    guessedActions.back().mEffects = {{Key::Mud(13003), 2}};
    guessedActions.back().mCost = 10;
    const Goap::Plan west = Goap::Planner::Find(start, {{Key::kRegion, 2}}, mine);
    ASSERT_TRUE(west.mFound);
    EXPECT_FALSE(Domain::StrandsSaves(start, west, mine, {dead}));
    EXPECT_TRUE(Domain::StrandsSaves(start, west, mine, {dead}, &guessedActions));
}

// The Rupture Farms return's path 15 (mt11b, seed 3): the trip west for #1003 can't be turned back, as the way back east along 213 waits on
// the chase spawner's Slig of 4009 dead (its switch 504009, which no action he can take gives), and #18022 and #18023 in the east were left:
// "can't be had from here". A trip that cuts a rescue off for a chase spawner's Slig he could still deal with from where he stands comes after
// those that cut nothing off; any other way that is one way only is as before the planner's to weigh.
TEST(BotAoSaves, ATripWestThatTheSpawnersSligShutsBehindHimStrandsTheRescuesInTheEast)
{
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const auto actions = [](const Goap::Fact& backNeeds)
    {
        std::vector<Goap::Action> as;
        const auto add = [&as](const char* name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects)
        {
            as.push_back(Goap::Action{});
            as.back().mName = name;
            as.back().mPre = std::move(pre);
            as.back().mEffects = std::move(effects);
            as.back().mCost = 10;
        };
        // (the way west shuts the door of 2462 behind him, as #1003's did, and the way back needs the door open and the other thing)
        add("Cross walk 4336,213->3687,216", {{Key::kRegion, 1}}, {{Key::kRegion, 2}, {Key::Switch(9001), 1}});
        add("Cross walk 3687,216->4336,213", {{Key::kRegion, 2}, {Key::Switch(9001), 0}, backNeeds}, {{Key::kRegion, 1}});
        add("Rescue Mudokon#18022", {{Key::kRegion, 1}}, {{Key::Mud(18022), 1}});
        return as;
    };
    const std::vector<std::vector<Goap::Fact>> others{{{Key::Mud(18022), 1}}};
    // the way back waits on the Slig of the spawner 4009: the one in the east is cut off
    const std::vector<Goap::Action> spawner = actions({Key::Switch(World::ChaseSpawnSwitch(4009)), 1});
    const Goap::Plan west = Goap::Planner::Find(start, {{Key::kRegion, 2}}, spawner);
    ASSERT_TRUE(west.mFound);
    EXPECT_TRUE(Domain::StrandsSaves(start, west, spawner, others));
    // the way back waits on something else nothing gives: the planner's to weigh, as before
    const std::vector<Goap::Action> other = actions({Key::Mud(7), 2});
    EXPECT_FALSE(Domain::StrandsSaves(start, Goap::Planner::Find(start, {{Key::kRegion, 2}}, other), other, others));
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

// RFR4: a rescue given up because the reflex off a floor turned him back from it three times is tried once more on coming back
// into the path, as one given up for killing him is (Bot::RetryGiveUpsHere): what turned him back, a Slig walking the floor the
// lead goes down onto, is elsewhere by then. The Rupture Farms return's path 4: #5006's lead down off 2588,675 run from the
// Slig of 2363..2538 three times, given up, and on the next visit from path 8 "can't be had from here"; a few frames
// earlier or later the same lead failed without the give-up and went through on that visit.
TEST(BotAoSaves, ARescueTheFleeTurnedHimBackFromIsTriedAgainBackInThePath)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 437, 100);
    const auto rescue = BotTestAccess::FleeTurnsThenBackIn(bot, "Rescue Mudokon#5006 via BirdPortal#3006", true, 3);
    EXPECT_TRUE(rescue.first);
    EXPECT_FALSE(rescue.second);
    // (a step of the way, not a rescue or a kill: given up, and kept given up)
    ::Bot::Bot other;
    BotTestAccess::Set(other, in, true, 437, 100);
    const auto step = BotTestAccess::FleeTurnsThenBackIn(other, "Cross walk 2363,316->2338,316", false, 3);
    EXPECT_TRUE(step.first);
    EXPECT_TRUE(step.second);
}

// Drives an EffectCheck frame by frame: bits(f) pressed, world/abe changed by step(f) before each frame. The failures.
static std::vector<Expect> RunEffects(EffectCheck& check, bool isAe, World& world, AbeState& abe, u32 from, u32 to, const std::function<u32(u32)>& bits,
                                      const std::function<void(u32)>& step)
{
    std::vector<Expect> failed;
    for (u32 f = from; f < to; f++)
    {
        abe.mFrame = f;
        step(f);
        check.Frame(isAe, abe, world, bits(f), failed);
    }
    return failed;
}

static AbeState EffectAbe()
{
    AbeState abe;
    abe.mValid = true;
    abe.mMove = Move::eIdle;
    abe.mX = 400;
    abe.mY = 100;
    abe.mOnGround = true;
    return abe;
}

// Both games' motions: what Abe goes into
TEST(BotEffects, AbesMotionsSayWhatHeGoesInto)
{
    EXPECT_EQ(GameView::ThroughOf(false, 156), Through::eDoor);
    EXPECT_EQ(GameView::ThroughOf(true, 114), Through::eDoor);
    EXPECT_EQ(GameView::ThroughOf(false, 77), Through::eWell);
    EXPECT_EQ(GameView::ThroughOf(true, 126), Through::eWheel);
    EXPECT_EQ(GameView::ThroughOf(false, 133), Through::eLift);
    EXPECT_EQ(GameView::ThroughOf(true, 111), Through::ePickUp);
    // AO: arming or disarming a UXB or a timed mine
    EXPECT_EQ(GameView::ThroughOf(false, 127), Through::eSlap);
    EXPECT_EQ(GameView::ThroughOf(false, 0), Through::eNone);
    EXPECT_EQ(GameView::ThroughOf(true, 0), Through::eNone);
}

// A throw is seen by what is left in his hand: one fewer, or the throw failed
TEST(BotEffects, AThrowIsSeenByOneFewerInHisHand)
{
    World world;
    world.mRocks = 3;
    AbeState abe = EffectAbe();
    EffectCheck check;
    const auto keys = [](u32 f) { return f < 108 ? static_cast<u32>(Btn::eThrow) : f < 114 ? static_cast<u32>(Btn::eThrow | Btn::eRight) : 0u; };
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 100, 114 + EffectCheck::kThrowFrames + 2, keys, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eThrow);
    EXPECT_EQ(failed[0].mHeld, 113u);
    failed = RunEffects(check, false, world, abe, 300, 400, [](u32 f) { return f < 314 ? static_cast<u32>(Btn::eThrow) : 0u; }, [&](u32 f) { world.mRocks = f >= 312 ? 2 : 3; });
    EXPECT_TRUE(failed.empty());
    EXPECT_EQ(check.mMet, 1);
    // nothing in his hand: no throw to look for
    world.mRocks = 0;
    failed = RunEffects(check, false, world, abe, 500, 600, [](u32 f) { return f < 508 ? static_cast<u32>(Btn::eThrow) : 0u; }, [](u32) {});
    EXPECT_TRUE(failed.empty());
    EXPECT_TRUE(check.Open().empty());
}

// The Slig taken over fires with the throw key: seen by its shoot motion
TEST(BotEffects, ASligsShotIsSeenByItsShootMotion)
{
    World world;
    world.mControlled = Speaker::eSlig;
    SligAt slig;
    slig.mPossessed = true;
    slig.mMotion = 0;
    world.mSligs.push_back(slig);
    AbeState abe = EffectAbe();
    EffectCheck check;
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 10, 10 + EffectCheck::kShootFrames + 3, [](u32 f) { return f == 10 ? static_cast<u32>(Btn::eThrow) : 0u; }, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eShoot);
    failed = RunEffects(check, false, world, abe, 100, 140, [](u32 f) { return f == 100 ? static_cast<u32>(Btn::eThrow) : 0u; },
                        [&](u32 f) { world.mSligs[0].mShooting = f >= 104; world.mSligs[0].mMotion = f >= 104 ? 6 : 0; });
    EXPECT_TRUE(failed.empty());
}

// Action: a rock at his feet is picked up (one more in hand); at nothing a use is looked for (his motion goes into one)
TEST(BotEffects, AnActionIsSeenByWhatItPickedUpOrWentInto)
{
    World world;
    world.mControlled = Speaker::eAbe;
    RockAt rock;
    rock.mX = 410;
    rock.mY = 100;
    world.mRocksDown.push_back(rock);
    AbeState abe = EffectAbe();
    abe.mMove = Move::eCrouch;
    EffectCheck check;
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 10, 10 + EffectCheck::kUseFrames + 3, [](u32 f) { return f == 10 ? static_cast<u32>(Btn::eAction) : 0u; }, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::ePickUp);
    failed = RunEffects(check, false, world, abe, 100, 160, [](u32 f) { return f == 100 ? static_cast<u32>(Btn::eAction) : 0u; }, [&](u32 f) { world.mRocks = f >= 115 ? 1 : 0; });
    EXPECT_TRUE(failed.empty());
    // nothing at his feet, stood: a use (a wheel turned) or nothing
    world.mRocksDown.clear();
    abe.mMove = Move::eIdle;
    failed = RunEffects(check, true, world, abe, 200, 200 + EffectCheck::kUseFrames + 3, [](u32 f) { return f == 200 ? static_cast<u32>(Btn::eAction) : 0u; }, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eUse);
    failed = RunEffects(check, true, world, abe, 300, 360, [](u32 f) { return f == 300 ? static_cast<u32>(Btn::eAction) : 0u; },
                        [&](u32 f) { abe.mThrough = f >= 305 && f < 330 ? Through::eWheel : Through::eNone; });
    EXPECT_TRUE(failed.empty());
}

// Up or down: a door, well, hoist or lift taken, a crouch, or the lift moving; up from standing at nothing is a failed effect
TEST(BotEffects, UpOrDownIsSeenByWhereItTookHim)
{
    World world;
    world.mControlled = Speaker::eAbe;
    AbeState abe = EffectAbe();
    EffectCheck check;
    const auto up = [](u32 f) { return f % 100 < 3 ? static_cast<u32>(Btn::eUp) : 0u; };
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 100, 100 + 3 + EffectCheck::kEnterFrames + 2, up, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eEnter);
    // into a door
    failed = RunEffects(check, false, world, abe, 200, 260, up, [&](u32 f) { abe.mThrough = f >= 206 ? Through::eDoor : Through::eNone; });
    EXPECT_TRUE(failed.empty());
    abe.mThrough = Through::eNone;
    // down: a crouch
    failed = RunEffects(check, false, world, abe, 300, 360, [](u32 f) { return f == 300 ? static_cast<u32>(Btn::eDown) : 0u; }, [&](u32 f) { abe.mMove = f >= 304 ? Move::eCrouch : Move::eIdle; });
    EXPECT_TRUE(failed.empty());
    // on a lift's rope: it moves him
    abe.mMove = Move::eLiftIdle;
    failed = RunEffects(check, false, world, abe, 400, 460, [](u32 f) { return f == 400 ? static_cast<u32>(Btn::eDown) : 0u; }, [&](u32 f) { abe.mY = f >= 410 ? 110 : 100; });
    EXPECT_TRUE(failed.empty());
    abe.mY = 100;
    failed = RunEffects(check, false, world, abe, 500, 500 + EffectCheck::kEnterFrames + 3, [](u32 f) { return f == 500 ? static_cast<u32>(Btn::eDown) : 0u; }, [](u32) {});
    EXPECT_EQ(failed.size(), 1u);
}

// AO's bells taken over: the chant held lets them go, seen by the pad driving Abe again. A press cut short by his death is no
// failed effect: the death answers for it (the 636 "did not chant" at the bells were all chants as a Scrab killed him).
TEST(BotEffects, AChantInTheBellsIsSeenByAbeBackAndADeathEndsWhatWasOpen)
{
    World world;
    world.mControlled = Speaker::eChimeLock;
    AbeState abe = EffectAbe();
    EffectCheck check;
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 10, 80, [](u32 f) { return f < 45 ? static_cast<u32>(Btn::eChant) : 0u; },
                                            [&](u32 f) { world.mControlled = f >= 41 ? Speaker::eAbe : Speaker::eChimeLock; });
    EXPECT_TRUE(failed.empty());
    EXPECT_EQ(check.mMet, 1);
    // Abe chants, and is killed before he can
    world.mControlled = Speaker::eAbe;
    failed = RunEffects(check, false, world, abe, 100, 200, [](u32 f) { return f < 110 ? static_cast<u32>(Btn::eChant) : 0u; }, [&](u32 f) { abe.mMove = f >= 120 ? Move::eDead : Move::eIdle; });
    EXPECT_TRUE(failed.empty());
    EXPECT_TRUE(check.Open().empty());
}

// A Slig taken over is not walked off a ledge's end where it comes down on a mine: it lands two cells out from the hoist's
// bottom at a walk, so a mine there blows it up and those by it; at a run it lands three out, past it (the Rupture Farms
// return's path 16: off 3562,1174 at a walk it came down at 3512 on the mine of 3501..3525, which killed it and Mudokon#10005)
TEST(BotAoSaves, ASligIsRunOffALedgesEndPastAMineWhereItWouldLandWalking)
{
    const auto build = [](s32 floorEnd, std::vector<s32> mines)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 100, 374, 100, 0));
        in.mLines.push_back(Line(250, 200, floorEnd, 200, 0));
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 350, 100, 374, 195));
        for (const s32 x : mines)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eHazard, x, 180, x + 24, 204));
        }
        NavGraph g;
        g.Build(in);
        return g;
    };
    World world;
    // no mine: walked off
    const NavGraph none = build(500, {});
    const s32 a = HoistDownAtAnEnd(none);
    ASSERT_GE(a, 0);
    EXPECT_EQ(Domain::SligOffLedgeEnd(none, world, none.Edges()[a]), 0);
    // the mine where it lands walking, the floor going on past it: run off
    const NavGraph run = build(500, {400});
    const s32 b = HoistDownAtAnEnd(run);
    ASSERT_GE(b, 0);
    EXPECT_TRUE(Domain::SligLandsOffLedgeEnd(run, run.Edges()[b]));
    EXPECT_EQ(Domain::SligOffLedgeEnd(run, world, run.Edges()[b]), 1);
    EXPECT_GE(Domain::SligWays(run, world, false)(run.Edges()[b]), 0);
    // the floor ends short of where it lands running: not that way at all
    const NavGraph shortFloor = build(420, {400});
    const s32 c = HoistDownAtAnEnd(shortFloor);
    ASSERT_GE(c, 0);
    EXPECT_EQ(Domain::SligOffLedgeEnd(shortFloor, world, shortFloor.Edges()[c]), -1);
    EXPECT_LT(Domain::SligWays(shortFloor, world, false)(shortFloor.Edges()[c]), 0);
    // another mine where it lands running: not that way
    const NavGraph both = build(500, {400, 440});
    const s32 d = HoistDownAtAnEnd(both);
    ASSERT_GE(d, 0);
    EXPECT_EQ(Domain::SligOffLedgeEnd(both, world, both.Edges()[d]), -1);
    EXPECT_LT(Domain::SligWays(both, world, false)(both.Edges()[d]), 0);
    // a mine only further on: walked off
    const NavGraph past = build(500, {470});
    const s32 f = HoistDownAtAnEnd(past);
    ASSERT_GE(f, 0);
    EXPECT_EQ(Domain::SligOffLedgeEnd(past, world, past.Edges()[f]), 0);
}

// AO: a hoist down that lands within reach of a bird portal's doves is not taken when one down from the floor across a gap,
// level with his and jumped onto from it, doesn't (the Rupture Farms return's path 16: down from 3562,1174 to 3562,1276, 62
// off the portal of 3624, its doves flew off every time; the guide jumps the gap left and comes down by the hoist of 3462)
TEST(BotNav, AnAoHoistDownIntoAMudokonsBirdPortalsDovesIsNotTakenWhereOneFromAcrossAGapIsNot)
{
    const auto build = [](s32 leftEnd)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(3177, 1276, 3904, 1276, 0));
        in.mLines.push_back(Line(3177, 1174, leftEnd, 1174, 0));
        in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, leftEnd - 23, 1175, leftEnd + 3, 1281));
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1175, 3577, 1281));
        NavGraph g;
        g.Build(in);
        return g;
    };
    // the Mudokons' portal (World's, not one of the map's features of his own)
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 10012, 3624, 1256, 3648, 1280));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10000, 3250, 1256, 3274, 1280));
    // the gap jumped across: the hoist by the portal not taken, the one across it taken
    const NavGraph g = build(3474);
    const NavEdge* nearDown = FindEdge(g, g.NodeAt(3562, 1174, false), g.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    const NavEdge* farDown = FindEdge(g, g.NodeAt(3462, 1174, false), g.NodeAt(3462, 1276, false), EdgeKind::eHoistDown);
    ASSERT_NE(nearDown, nullptr);
    ASSERT_NE(farDown, nullptr);
    EXPECT_TRUE(::Bot::Bot::FallScaresPortal(g, world, *nearDown, nullptr));
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(g, world, *farDown, nullptr));
    // a floor across a gap too wide to jump: the hoist by the portal is the only way down from his, taken all the same
    const NavGraph wide = build(3274);
    const NavEdge* onlyDown = FindEdge(wide, wide.NodeAt(3562, 1174, false), wide.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    ASSERT_NE(onlyDown, nullptr);
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(wide, world, *onlyDown, nullptr));
    // with no Mudokon left to bring there, no matter
    world.mEntities[1].mGone = true;
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(g, world, *nearDown, nullptr));
}

// AO, saving them: a Mudokon's own lead out of a blast's reach (Key::Aside) doesn't make it wanted as it is: that is a step
// on its own way to its portal (the Rupture Farms return's path 16, #10005 by Mine#10011 left for its own lead aside, and the
// mine in the way of its portal never went)
TEST(BotDomain, AMudokonLedOutOfABlastIsNotWantedAsItIsForThat)
{
    const u32 here = Key::kRegion;
    const Goap::Fact saved{Key::Mud(10005), 1};
    std::vector<Goap::Action> actions;
    actions.push_back({"Lead Mudokon#10005 out of the blast", {{here, 1}, {Key::Mud(10005), 0}, {Key::Aside(10005), 0}}, {{Key::Aside(10005), 1}, {here, 1}}, 300});
    actions.push_back({"Blow up the mine", {{here, 1}, {Key::Aside(10005), 1}}, {{Key::Switch(11), 1}}, 300});
    actions.push_back({"Rescue", {{here, 1}, {Key::Mud(10005), 0}, {Key::Switch(11), 1}}, {saved}, 400});
    Goap::State start;
    start.Set(here, 1);
    EXPECT_FALSE(Domain::WantedAsItIs(start, saved, actions, false));
    // another Mudokon's lead aside is no step of its own
    actions[0].mEffects.push_back({Key::Aside(10006), 1});
    actions[0].mEffects.erase(actions[0].mEffects.begin());
    EXPECT_TRUE(Domain::WantedAsItIs(start, saved, actions, false));
}

// AO, saving them: a way not along a floor that lands him within reach of a Mudokons' bird portal's doves from out of it,
// where no walk from there goes off the portal's screen, is dear for the planner (the Rupture Farms return's path 16: the
// hoist down to 3562 and the running jump to 3587 by the portal of 3624, between Mine#10011 and the wall of 3676; #10000 was
// chanted for in vain for good). Where a walk goes off that screen and back, not (the Stock Yards' path 2, the fall to 5710).
TEST(BotNav, AnAoWayThatLandsByAMudokonsBirdPortalsDovesIsDear)
{
    const auto build = [](bool walled)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(3177, 1276, walled ? 3904 : 4500, 1276, 0));
        in.mLines.push_back(Line(3177, 1174, 3474, 1174, 0));
        in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
        if (walled)
        {
            in.mLines.push_back(Line(3676, 1042, 3676, 1351, 2));
        }
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3451, 1175, 3477, 1281));
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1175, 3577, 1281));
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, 3501, 1254, 3525, 1278));
        NavGraph g;
        g.Build(in);
        return g;
    };
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 10012, 3624, 1256, 3648, 1280));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10000, 3250, 1256, 3274, 1280));
    const NavGraph g = build(true);
    const NavEdge* nearDown = FindEdge(g, g.NodeAt(3562, 1174, false), g.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    const NavEdge* farDown = FindEdge(g, g.NodeAt(3462, 1174, false), g.NodeAt(3462, 1276, false), EdgeKind::eHoistDown);
    const NavEdge* walk = FindEdge(g, g.NodeAt(3537, 1276, false), g.NodeAt(3562, 1276, false), EdgeKind::eWalk);
    ASSERT_NE(nearDown, nullptr);
    ASSERT_NE(farDown, nullptr);
    ASSERT_NE(walk, nullptr);
    EXPECT_TRUE(Domain::LandsByDoves(g, world, *nearDown));
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *farDown));
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *walk));
    // no wall, the floor going on into the next screen: walked off it to the right and back, not dear
    const NavGraph open = build(false);
    const NavEdge* openDown = FindEdge(open, open.NodeAt(3562, 1174, false), open.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    ASSERT_NE(openDown, nullptr);
    EXPECT_FALSE(Domain::LandsByDoves(open, world, *openDown));
    // the portal gone: no matter
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *nearDown));
}

// AO, saving them: the reflex that zaps a Slig facing him on his floor with the Shrykull's power cuts in on a chant as the
// Shrykull still on its way to its cell, not on one where he stands nor one with the ring (the Rupture Farms return's path 16:
// the three Sligs of switch 171 facing him at 5732 as he went on to chant from 5648, shot six times)
TEST(BotAoSaves, TheShrykullZapReflexCutsInOnAChantStillOnItsWay)
{
    // (the reflex cuts in unless the running task says it is using up a power from where he stands)
    const ActionTask further(MakeChant(82, Power::eShrykull));
    EXPECT_FALSE(further.IsUsingUpAPower(101));
    const ActionTask here(MakeChant(101, Power::eShrykull));
    EXPECT_TRUE(here.IsUsingUpAPower(101));
    const ActionTask ring(MakeChant(82, Power::eRing));
    EXPECT_TRUE(ring.IsUsingUpAPower(101));
}

// AO, saving them: a way that lands by a bird portal's doves is dear only while a Mudokon is left to bring there. With all of
// the path's Mudokons saved or dead, scaring them off costs nothing (the Stock Yards' return, path 3: the running jump over the
// mines to 4636 by the portal of 4660, with no Mudokon there, made dear; he spent path 2's rock on the walk round instead and
// was stuck there)
TEST(BotNav, AnAoWayThatLandsByABirdPortalsDovesIsNotDearWithNoMudokonLeft)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3177, 1276, 3904, 1276, 0));
    in.mLines.push_back(Line(3177, 1174, 3474, 1174, 0));
    in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
    in.mLines.push_back(Line(3676, 1042, 3676, 1351, 2));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3451, 1175, 3477, 1281));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1175, 3577, 1281));
    in.mFeatures.push_back(Feature(FeatureKind::eHazard, 3501, 1254, 3525, 1278));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 10012, 3624, 1256, 3648, 1280));
    const NavEdge* down = FindEdge(g, g.NodeAt(3562, 1174, false), g.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    ASSERT_NE(down, nullptr);
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *down));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10000, 3250, 1256, 3274, 1280));
    EXPECT_TRUE(Domain::LandsByDoves(g, world, *down));
    world.mEntities.back().mGone = true;
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *down));
}

// AO, saving them: a rescue or a kill given up where it was gone to because a Slig that can't be taken over watches it and never
// leaves its screen, with its goal set out on from another screen, is taken back to before the goal was set out on, as a death
// there would have been. The Stock Yards' path 3: #7010's, through the portal of 4561,795 to 290,314; left there, the way out
// was past an awake Slig to the mines of 1364,214, 85 deaths.
TEST(BotAoSaves, ARescueAWatcherKeepsHimFromIsTakenBackToBeforeItsGoal)
{
    const u32 never = ::Bot::FailFlag::kNeverLeavesItsScreen;
    EXPECT_TRUE(::Bot::Bot::StrandTakeBack(false, true, true, never, 2, 5, 0));
    EXPECT_TRUE(::Bot::Bot::StrandTakeBack(false, true, true, never, 2, 5, 1));
    // twice in a path at most
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(false, true, true, never, 2, 5, 2));
    // set out on from the same screen: nothing to take back
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(false, true, true, never, 2, 2, 0));
    // another failure, not a rescue or a kill, AE, or not saving them: as before
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(false, true, true, ::Bot::FailFlag::kOtherMudNearer, 2, 5, 0));
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(false, true, false, never, 2, 5, 0));
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(true, true, true, never, 2, 5, 0));
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(false, false, true, never, 2, 5, 0));
}

// AO: a Slig taken over walks on over a trap door that is shut; it is not sent down through it (Domain::SligWays). The Rupture
// Farms return's path 15: the Slig at 7555,315 sent down through the shut trap door of 7619..7643 to the lever under it.
TEST(BotSligs, ATakenOverSligsWayDoesNotFallThroughAShutTrapDoor)
{
    NavInput in;
    in.mIsAe = false;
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
    in.mIsAe = true;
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

// AO, saving them: the shot over the Mudokons in its line waits for each of them to be seen ducking (its motion, Entity::mAct), not
// just low: with the timing 12 frames on, the Stock Yards' path 2's #8013 was low but not ducking for the look-out and was shot
// after one. Knocked down or dead is no matter; one out of the line is none.
TEST(BotTasks, AoAShotWaitsForEachMudokonInItsLineToBeSeenDucking)
{
    World world;
    SligAt me;
    me.mX = 5710;
    me.mY = 795;
    me.mPossessed = true;
    me.mFacingLeft = true;
    for (const auto& [id, x] : {std::pair<u32, s32>{8011, 5636}, std::pair<u32, s32>{8013, 5512}})
    {
        Entity mud = MakeEntity(EntityKind::eMudokon, id, x - 12, 775, x + 12, 799);
        mud.mLive = true;
        mud.mLiveX = x;
        mud.mLiveY = 795;
        mud.mLiveTop = 785;
        world.mEntities.push_back(mud);
    }
    // both low, neither seen ducking: no
    EXPECT_FALSE(ClearSligTask::AoLineDucking(world, me, 5435, 0, 5435));
    world.mEntities[0].mAct = MudDoing::eDucking;
    EXPECT_FALSE(ClearSligTask::AoLineDucking(world, me, 5435, 0, 5435));
    world.mEntities[1].mAct = MudDoing::eDucking;
    EXPECT_TRUE(ClearSligTask::AoLineDucking(world, me, 5435, 0, 5435));
    // crouched is not ducking
    world.mEntities[1].mAct = MudDoing::eCrouched;
    EXPECT_FALSE(ClearSligTask::AoLineDucking(world, me, 5435, 0, 5435));
    // knocked down: no matter
    world.mEntities[1].mAct = MudDoing::eBeaten;
    EXPECT_TRUE(ClearSligTask::AoLineDucking(world, me, 5435, 0, 5435));
    // out of the line (a target short of it, or the other way): no matter
    world.mEntities[1].mAct = MudDoing::eOther;
    EXPECT_TRUE(ClearSligTask::AoLineDucking(world, me, 5600, 0, 5600));
    EXPECT_TRUE(ClearSligTask::AoLineDucking(world, me, 5900, 0, 5900));
    // the one to die: no matter
    EXPECT_TRUE(ClearSligTask::AoLineDucking(world, me, 5435, 8013, 5435));
}

// AO: a ring pulled from the cell a run into its trap door starts from (NavGraph::RunIntoTrap) is landed into that run, as one with
// the door's edge further along: the Rupture Farms return's path 15, ring #6000 pulled at 7508 with its door at 7619..7643; stood
// up first, he set off 38 frames after the grab and ran over the shut door
TEST(BotAoSaves, ARingPulledWhereARunIntoItsDoorStartsIsLandedIntoThatRun)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(7287, 316, 7618, 316, 0));
    in.mLines.push_back(Line(7644, 316, 7927, 316, 0));
    in.mLines.push_back(Line(7640, 695, 7672, 695, 0));
    in.mLines.push_back(Line(7698, 695, 7899, 695, 0));
    in.mLines.push_back(Line(7546, 793, 7920, 793, 0));
    in.mLines.push_back(Line(7314, 793, 7519, 793, 0));
    in.mLines.push_back(Line(7646, 576, 7646, 705, 1));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 7619, 316, 7643, 340);
    trap.mSwitch = 5;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 back = g.NodeAt(7508, 316, false, 12);
    const s32 ledge = g.NodeAt(7708, 695, false, 12);
    ASSERT_GE(back, 0);
    ASSERT_GE(ledge, 0);
    s32 run = -1;
    s32 walk = -1;
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        const NavEdge& e = g.Edges()[i];
        if (e.mFrom == back && e.mTo == ledge && e.mKind == EdgeKind::eFall && e.mRunIn)
        {
            run = static_cast<s32>(i);
        }
        if (e.mFrom == back && e.mKind == EdgeKind::eWalk)
        {
            walk = static_cast<s32>(i);
        }
    }
    ASSERT_GE(run, 0);
    ASSERT_GE(walk, 0);
    EXPECT_EQ(TimedDoorTask::LandRunWay(g, back, run), 1);
    // (any other way from his own cell: no run to make)
    EXPECT_EQ(TimedDoorTask::LandRunWay(g, back, walk), 0);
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

// AO, saving them: a Slig taken over is walked into the zone that lets out spawners' Sligs which walk no chase (SpawnZoneWalk): the
// take-over gives the zone's switch, the throws at the Sligs it lets out want that switch, and the way down into the zone wants
// them dead. So the plan for them is: the Slig taken over and walked in, then a grenade from over the hole. The Rupture Farms
// return's path 15: "Possess the Slig below you and have him drop down one level ... Four other Sligs fall from the sky and kill
// you. Now ... start throwing grenades down the hole".
TEST(BotDomain, AnAoSligTakenOverIsWalkedIntoTheZoneThatLetsOutSligsToBeThrownAt)
{
    const NavInput in = SpawnTrapInput();
    World world = SpawnTrapWorld();
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(5485, 792, false, 12);
    ASSERT_GE(from, 0);
    const NavFeature& zone = in.mFeatures.back();
    ASSERT_EQ(zone.mKind, FeatureKind::eSwitchZone);
    const s32 into = Domain::SpawnZoneWalk(g, world, from, zone);
    std::string downs;
    for (const NavEdge& e : g.Edges())
    {
        if (g.Nodes()[e.mFrom].mY == 792 && g.Nodes()[e.mTo].mY != 792)
        {
            downs += std::string(EdgeKindName(e.mKind)) + " " + std::to_string(g.Nodes()[e.mFrom].mX) + "->" + std::to_string(g.Nodes()[e.mTo].mX) + "," + std::to_string(g.Nodes()[e.mTo].mY) + "; ";
        }
    }
    ASSERT_GE(into, 0) << downs;
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(into)].mY, 1175);
    EXPECT_GE(g.Nodes()[static_cast<std::size_t>(into)].mX, 5573);
    EXPECT_LE(g.Nodes()[static_cast<std::size_t>(into)].mX, 5745);
    const s32 abe = g.NodeAt(5635, 690, false, 12);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    s32 walkIn = -1;
    std::set<u32> thrown;
    bool downNeedsThemDead = false;
    s32 inAfter = 0;
    for (std::size_t i = 0; i < d.mActions.size(); i++)
    {
        const Goap::Action& a = d.mActions[i];
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
        if (st.mKind == StepKind::eBurstSlig && st.mEntity == 17008 && st.mZone != 0 && HasFact(a.mEffects, Key::Switch(60), 1))
        {
            walkIn = static_cast<s32>(i);
            EXPECT_TRUE(HasFact(a.mEffects, Key::Mud(17008), 2));
            EXPECT_EQ(st.mZone - 1, into);
        }
        // (a grenade for the one that stands on that floor is gone in after, down the hole into the zone: with the four dead first)
        if (st.mKind == StepKind::eGrenade && st.mEntity == 18002 && g.Nodes()[static_cast<std::size_t>(st.mEdge)].mY < 1000)
        {
            inAfter++;
            for (u32 id = 18009; id <= 18012; id++)
            {
                EXPECT_TRUE(HasFact(a.mPre, Key::Mud(id), 2)) << a.mName << " " << id;
            }
        }
        if (st.mKind == StepKind::eGrenade && st.mEntity >= 18009)
        {
            EXPECT_TRUE(HasFact(a.mPre, Key::Switch(60), 1)) << a.mName;
            EXPECT_TRUE(HasFact(a.mEffects, Key::Mud(st.mEntity), 2)) << a.mName;
            thrown.insert(st.mEntity);
        }
        if (st.mKind == StepKind::eCross && st.mEdge >= 0 && g.Edges()[static_cast<std::size_t>(st.mEdge)].mKind == EdgeKind::eFall)
        {
            const NavNode& to = g.Nodes()[g.Edges()[static_cast<std::size_t>(st.mEdge)].mTo];
            const NavNode& off = g.Nodes()[g.Edges()[static_cast<std::size_t>(st.mEdge)].mFrom];
            if (off.mY == 792 && to.mY == 1175 && to.mX >= 5573 && to.mX <= 5745 && !HasFact(a.mPre, Key::kInvisNow, 1))
            {
                downNeedsThemDead = true;
                for (u32 id = 18009; id <= 18012; id++)
                {
                    EXPECT_TRUE(HasFact(a.mPre, Key::Mud(id), 2)) << a.mName << " " << id;
                }
            }
        }
    }
    ASSERT_GE(walkIn, 0) << d.Text();
    EXPECT_EQ(thrown, (std::set<u32>{18009, 18010, 18011, 18012})) << d.Text();
    EXPECT_TRUE(downNeedsThemDead) << d.Text();
    EXPECT_GT(inAfter, 0) << d.Text();
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(18011), 2}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << d.Text();
    bool sprung = false;
    std::string steps;
    for (const s32 step : plan.mSteps)
    {
        const Goap::Action& a = d.mActions[static_cast<std::size_t>(step)];
        sprung = sprung || (d.mSteps[static_cast<std::size_t>(a.mTag)].mKind == StepKind::eBurstSlig && d.mSteps[static_cast<std::size_t>(a.mTag)].mZone != 0 && HasFact(a.mEffects, Key::Switch(60), 1));
        steps += d.mActions[static_cast<std::size_t>(step)].mName + "; ";
    }
    EXPECT_TRUE(sprung) << steps;
    EXPECT_EQ(d.mSteps[static_cast<std::size_t>(d.mActions[static_cast<std::size_t>(plan.mSteps.back())].mTag)].mKind, StepKind::eGrenade);
    // sprung already: nothing to walk a Slig into
    world.mSwitches[60] = 1;
    EXPECT_LT(Domain::SpawnZoneWalk(g, world, from, zone), 0);
    // ones that come out chasing: not walked into
    const World chasers = SpawnTrapWorld(true);
    EXPECT_LT(Domain::SpawnZoneWalk(g, chasers, from, zone), 0);
}

// AO, saving them: which spawner's each of the Sligs a zone let out is can't be told from over them: the grenade thrown at one has
// done its work when one fewer of them is about (GrenadeSligTask::GotOneLetOut), not only when its own spawner's is the one dead
TEST(BotTasks, AGrenadeForASligAZoneLetOutIsDoneWhenOneFewerIsAbout)
{
    EXPECT_TRUE(GrenadeSligTask::GotOneLetOut(true, true, 3, 4));
    EXPECT_TRUE(GrenadeSligTask::GotOneLetOut(true, true, 0, 2));
    // none fewer, not thrown yet, or not one of those: no
    EXPECT_FALSE(GrenadeSligTask::GotOneLetOut(true, true, 4, 4));
    EXPECT_FALSE(GrenadeSligTask::GotOneLetOut(true, false, 3, 4));
    EXPECT_FALSE(GrenadeSligTask::GotOneLetOut(false, true, 3, 4));
}

// AO, saving them: after the Slig taken over was walked in and shot some of them, the ones left are out on their floor (seen there,
// each its spawner's own) with the zone's switch on: thrown at from the screen over them, and planned so. The Rupture Farms
// return's path 15: Slig#17008 shot #18002, #18009 and #18012 before it died; #18010 at 5585 and #18011 at 5660 were left with
// him on the ledge of 690, and no throw was planned for them.
TEST(BotDomain, AnAoSpawnersSligsLeftAfterTheWalkInAreThrownAtFromOverThem)
{
    const NavInput in = SpawnTrapInput();
    World world = SpawnTrapWorld();
    NavGraph g;
    g.Build(in);
    world.mSwitches[60] = 1;
    world.mAbeX = 5410;
    world.mAbeY = 690;
    for (Entity& e : world.mEntities)
    {
        if (e.mId == 17008 || e.mId == 18002 || e.mId == 18009 || e.mId == 18012)
        {
            e.mGone = true;
        }
        if (e.mId == 18010 || e.mId == 18011)
        {
            e.mLive = true;
            // (each with its back to where the way down lands, 5685: no Slig faces it)
            e.mLiveX = e.mId == 18010 ? 5585 : 5710;
            e.mLiveY = 1174;
            SligAt at;
            at.mX = e.mLiveX;
            at.mY = 1174;
            at.mFacingLeft = e.mId == 18010;
            at.mId = e.mId;
            at.mBeatMin = e.mBeatMin;
            at.mBeatMax = e.mBeatMax;
            world.mSligs.push_back(at);
        }
    }
    std::set<u32> targets;
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, world, &g))
    {
        if (t.mSlig >= 18009)
        {
            targets.insert(t.mSlig);
            EXPECT_TRUE(t.mStays) << t.mSlig;
            EXPECT_EQ(t.mLetOut, 0) << t.mSlig;
        }
    }
    EXPECT_EQ(targets, (std::set<u32>{18010, 18011}));
    const s32 abe = g.NodeAt(5410, 690, false, 12);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(18010), 2}, {Key::Mud(18011), 2}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << d.Text();
    s32 throws = 0;
    for (const s32 step : plan.mSteps)
    {
        const Goap::Action& a = d.mActions[static_cast<std::size_t>(step)];
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
        if (st.mKind == StepKind::eGrenade)
        {
            throws++;
            // (from up over them, not from their floor)
            EXPECT_LT(g.Nodes()[static_cast<std::size_t>(st.mEdge)].mY, 1000) << a.mName;
        }
    }
    EXPECT_EQ(throws, 2);
    // (and the way down to their floor is there still, with the two dead first)
    s32 downs = 0;
    std::string falls;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
        if (st.mKind != StepKind::eCross || st.mEdge < 0)
        {
            continue;
        }
        const NavEdge& e = g.Edges()[static_cast<std::size_t>(st.mEdge)];
        // (seen: unseen is another matter)
        if (g.Nodes()[e.mFrom].mY < 1000 && g.Nodes()[e.mTo].mY == 1175 && !HasFact(a.mPre, Key::kInvisNow, 1))
        {
            downs++;
            falls += a.mName + "; ";
            std::string needs;
            for (const Goap::Fact& f : a.mPre)
            {
                needs += std::to_string(f.mKey) + "=" + std::to_string(f.mValue) + " ";
            }
            EXPECT_TRUE(HasFact(a.mPre, Key::Mud(18010), 2) && HasFact(a.mPre, Key::Mud(18011), 2)) << a.mName << " needs " << needs;
        }
    }
    EXPECT_GT(downs, 0) << d.Text();
    // (with the power to go unseen in hand, the same: they are watchers known by name, and the way down seen is there with them dead)
    world.mInvisCharge = true;
    const Domain withPower = Domain::Build(g, world, abe, nullptr, false, true);
    s32 seenDowns = 0;
    for (const Goap::Action& a : withPower.mActions)
    {
        const DomainStep& st = withPower.mSteps[static_cast<std::size_t>(a.mTag)];
        if (st.mKind != StepKind::eCross || st.mEdge < 0)
        {
            continue;
        }
        const NavEdge& e = g.Edges()[static_cast<std::size_t>(st.mEdge)];
        if (g.Nodes()[e.mFrom].mY < 1000 && g.Nodes()[e.mTo].mY == 1175 && !HasFact(a.mPre, Key::kInvisNow, 1))
        {
            seenDowns++;
            EXPECT_TRUE(HasFact(a.mPre, Key::Mud(18010), 2) && HasFact(a.mPre, Key::Mud(18011), 2)) << a.mName;
        }
    }
    EXPECT_GT(seenDowns, 0) << withPower.Text();
}

// AO, saving them: a death at the very frame and place of the last one at that action is no further try of it: the save gone back
// to was too late to change anything. The Rupture Farms return's path 15: #11005's rescue died at f=6586, then at 7393 and, from
// the save of 7386, at 7393 again: three, and the rescue was given up with the earlier save never tried. Not for ever: twice.
TEST(BotAoSaves, ADeathAtTheFrameAndPlaceOfTheLastIsNotAnotherTryOfTheAction)
{
    const std::array<s32, 3> last{7393, 5560, 793};
    EXPECT_TRUE(BotTestAccess::SameDeathAgain(false, true, last, 7393, 5560, 793, 0));
    EXPECT_TRUE(BotTestAccess::SameDeathAgain(false, true, last, 7393, 5560, 793, 1));
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(false, true, last, 7393, 5560, 793, 2));
    // (another frame or place is another try)
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(false, true, last, 7394, 5560, 793, 0));
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(false, true, last, 7393, 5535, 793, 0));
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(false, true, {6586, 5510, 793}, 7393, 5560, 793, 0));
    // (AO's save_all only)
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(true, true, last, 7393, 5560, 793, 0));
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(false, false, last, 7393, 5560, 793, 0));
}

// AE and AO, saving them: a Mudokon's death under the task is not a death of Abe's at that place, nor is the very death again (frame
// and place) from the same save, up to twice: the six at one place that give up the only way to a Mudokon are his own. FeeCo Depot's
// path 4: the same death at 1262,720 six times from one save, "Cross well ...: Abe has died 6 times"; the Mines' path 5: a Mudokon run
// over by the car three times, "giving up on Ride MineCar#2000: Abe has died 6 times" (Abe did not die).
TEST(BotSaves, AMudokonsDeathOrTheSameDeathAgainIsNotAbesDeathAtAPlace)
{
    const std::array<s32, 3> last{7393, 1262, 720};
    // (a Mudokon died, at whatever frame and place)
    EXPECT_FALSE(BotTestAccess::CountsAsAbesDeath(true, true, {0, 0, 0}, 9000, 3012, 719, 0));
    EXPECT_FALSE(BotTestAccess::CountsAsAbesDeath(true, true, last, 7393, 1262, 720, 5));
    // (his own, a different one each time: counted)
    EXPECT_TRUE(BotTestAccess::CountsAsAbesDeath(true, false, {0, 0, 0}, 9000, 3012, 719, 0));
    EXPECT_TRUE(BotTestAccess::CountsAsAbesDeath(true, false, last, 7394, 1262, 720, 0));
    // (the very one again: not, twice at most)
    EXPECT_FALSE(BotTestAccess::CountsAsAbesDeath(true, false, last, 7393, 1262, 720, 0));
    EXPECT_FALSE(BotTestAccess::CountsAsAbesDeath(true, false, last, 7393, 1262, 720, 1));
    EXPECT_TRUE(BotTestAccess::CountsAsAbesDeath(true, false, last, 7393, 1262, 720, 2));
    // (not saving them: as it was)
    EXPECT_TRUE(BotTestAccess::CountsAsAbesDeath(false, true, last, 7393, 1262, 720, 0));
}

// AO: nor is an awake Slog as near as holds a save off time to stand for the first save: no save comes of the wait, and the
// Slog comes for him. The Rupture Farms return's path 18, begun at 5560,314 with the Slog of 5793,315 after him: bitten 108
// frames into the wait, with nothing to go back to.
TEST(BotStart, AnAwakeSlogNearHimIsNoTimeToStandForTheFirstSave)
{
    NavInput in = AoInput();
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(5200, 314, 6100, 314, 0));
    NavGraph g;
    g.Build(in);
    SlogAt slog;
    slog.mX = 5793;
    slog.mY = 315;
    slog.mChasing = true;
    EXPECT_TRUE(::Bot::Bot::SlogHoldsSaveOff(slog, 5560, 314));
    EXPECT_TRUE(::Bot::Bot::NoWaitForFirstSave(g, {}, {slog}, 5560, 314, false));
    // (one on a ledge over him, awake and not after him yet, as well: the save is held off all the same)
    SlogAt over = slog;
    over.mChasing = false;
    over.mX = 5549;
    over.mY = 208;
    EXPECT_TRUE(::Bot::Bot::NoWaitForFirstSave(g, {}, {over}, 5560, 314, false));
    // (not one asleep, nor one too far off to hold a save off)
    SlogAt asleep = slog;
    asleep.mAsleep = true;
    SlogAt away = slog;
    away.mX = 5960;
    SlogAt below = slog;
    below.mY = 520;
    EXPECT_FALSE(::Bot::Bot::SlogHoldsSaveOff(asleep, 5560, 314));
    EXPECT_FALSE(::Bot::Bot::SlogHoldsSaveOff(away, 5560, 314));
    EXPECT_FALSE(::Bot::Bot::NoWaitForFirstSave(g, {}, {asleep, away, below}, 5560, 314, false));
}

// A Slog after him as he runs for a running jump at a ledge: the jump is taken out of the run while its take-off is still
// ahead, a cell or less too. The Rupture Farms return's path 10, the ledge of 1464,216, take-offs at 1389 and 1414: seen at
// 1357 he jumped; seen a frame later, at 1364, a cell short, or at 1370, the run was let go of, slid out under the ledge to
// 1464, and the Slig of 1539 shot him as he came back for a run-up.
TEST(BotFlee, TheRunningJumpOffASlogsFloorIsTakenFromTheRunACellShortOfItsTakeOff)
{
    // (seen from well short of it, as before)
    EXPECT_TRUE(SlogFleeTask::JumpsFromRun(Move::eRun, 32));
    // (a cell short, and less: the hop is still looked for as the run reaches the take-off)
    EXPECT_TRUE(SlogFleeTask::JumpsFromRun(Move::eRun, 25));
    EXPECT_TRUE(SlogFleeTask::JumpsFromRun(Move::eRun, 19));
    EXPECT_TRUE(SlogFleeTask::JumpsFromRun(Move::eRun, 7));
    // (at the take-off or past it the run has looked already: from a stand)
    EXPECT_FALSE(SlogFleeTask::JumpsFromRun(Move::eRun, 0));
    EXPECT_FALSE(SlogFleeTask::JumpsFromRun(Move::eRun, -6));
    // (and only out of a run)
    EXPECT_FALSE(SlogFleeTask::JumpsFromRun(Move::eWalk, 25));
    EXPECT_FALSE(SlogFleeTask::JumpsFromRun(Move::eIdle, 25));
}

// AO save_all: a way down onto another screen in front of a Slig the map has face the landing is planned only with that Slig
// dead: its screen is not loaded while he stands at the take-off, so the map's facing is all there is to see, and the wait
// for it to turn (GoToTask) never ends. And the way with it dead is an action of its own name, which a failure of the plain
// way does not rule out. The Rupture Farms return's path 15: "Cross fall 4536,795->4611,1172" in front of Slig#12004,
// planned plain, refused where it was planned, and given up with its dead-first twin.
TEST(BotPlan, AWayDownInFrontOfASligOnTheScreenBelowIsOnlyWithItDead)
{
    std::string all;
    const auto ways = [&all](s32 topY, s32 ledgeY, bool facesLanding, std::vector<std::string>& plain, std::vector<std::string>& dead)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, topY, 500, topY, 0));
        in.mLines.push_back(Line(240, ledgeY, 900, ledgeY, 0));
        in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 0, ledgeY - 30, 2000, ledgeY + 20));
        in.mFeatures.back().mAnyScale = true;
        NavGraph g;
        g.Build(in);
        World world;
        Entity slig = MakeEntity(EntityKind::eSlig, 7000, 687, ledgeY - 40, 712, ledgeY);
        slig.mOp = facesLanding ? 1 : 0;
        world.mEntities.push_back(slig);
        const s32 abe = g.NodeAt(300, topY, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        plain.clear();
        dead.clear();
        all = std::to_string(g.Nodes().size()) + " nodes, " + std::to_string(g.Edges().size()) + " edges, abe " + std::to_string(abe) + ": ";
        for (const Goap::Action& a : d.mActions)
        {
            all += a.mName + "; ";
            if (a.mName.find("Cross fall ") != 0 && a.mName.find("Cross hoist_down ") != 0 && a.mName.find("Cross hop ") != 0)
            {
                continue;
            }
            const bool needsDead = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(7000), 2}) != a.mPre.end();
            (needsDead ? dead : plain).push_back(a.mName);
        }
    };
    std::vector<std::string> plain;
    std::vector<std::string> dead;
    // (the ledge on the screen below, the Slig facing the landing: only with it dead)
    ways(400, 800, true, plain, dead);
    EXPECT_TRUE(plain.empty()) << all;
    EXPECT_FALSE(dead.empty()) << all;
    // (with its back to the landing: no Slig to mind)
    ways(400, 800, false, plain, dead);
    EXPECT_FALSE(plain.empty()) << all;
    EXPECT_TRUE(dead.empty());
    // (on the take-off's own screen it is seen from up there, and the wait for it to turn is a way: both, as before, and under
    // two names: the plain way given up does not take the way with it dead along)
    ways(100, 250, true, plain, dead);
    EXPECT_FALSE(plain.empty()) << all;
    ASSERT_FALSE(dead.empty()) << all;
    for (const std::string& name : dead)
    {
        EXPECT_EQ(std::find(plain.begin(), plain.end(), name), plain.end()) << name;
    }
}

// AO: a running jump at a hoist over a gap past his floor's end takes off from a cell from which the jump is in the hoist's
// box while it still rises or flies level: two or three cells short of it, not three and a half with floor still under the
// flight. The Rupture Farms return's path 15: "GoTo 4611,694" from 4386,795 took the jump
// at hoist 11000 from 4486, four cells short of it, went through the hoist's box at its bottom, falling, and caught the
// floor's rim beyond; from 4511 and from 4536 it catches the ledge (measured).
TEST(BotNav, AoARunJumpAtAHoistFromAStandTakesOffAtItsTakeOffCell)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(4124, 795, 4550, 795, 0));
    in.mLines.push_back(Line(4600, 795, 4898, 795, 0));
    in.mLines.push_back(Line(4574, 694, 4848, 694, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 4574, 698, 4598, 795);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(4586, 694, false);
    ASSERT_GE(top, 0);
    s32 jumps = 0;
    for (const NavEdge& e : g.Edges())
    {
        const NavNode& from = g.Nodes()[e.mFrom];
        if (e.mKind != EdgeKind::eRunJump || e.mTo != top || from.mY != 795 || from.mX > 4550)
        {
            continue;
        }
        jumps++;
        // (two or three cells short of the hoist)
        EXPECT_TRUE(e.mX == 4511 || e.mX == 4536) << "from " << from.mX << " takes off at " << e.mX << " cost " << e.mCost;
        // (and never behind where the edge starts: from the take-off cell itself GoToTask steps a cell back for the run)
        EXPECT_GE(e.mX, from.mX) << "from " << from.mX << " takes off at " << e.mX << " cost " << e.mCost;
    }
    EXPECT_GT(jumps, 0);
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

// The plan for that Slig dead: the take-over from its ledge's end with the swap in it, and the task that does it begins with
// the swap
TEST(BotPlan, TheSwapComesBeforeTheTakeOver)
{
    const NavInput in = SwapLedge();
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 4386, 795);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(SwapLedgeSlig(true));
    world.mSligs.push_back(SwapSligAt(4661, 694));
    const NavGraph& g = bot.Nav();
    const s32 abe = g.NodeAt(4386, 795, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(11006), 2}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    ASSERT_EQ(plan.mSteps.size(), 1u);
    const Goap::Action& action = d.mActions[static_cast<std::size_t>(plan.mSteps[0])];
    const DomainStep& take = d.mSteps[static_cast<std::size_t>(action.mTag)];
    EXPECT_EQ(take.mKind, StepKind::eBurstSlig);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(take.mEdge)].mX, 4586);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(take.mEdge)].mY, 694);
    ASSERT_NE(take.mSwap, 0);
    // (its task: first to the run's start for the jump at the hoist, not to the ledge to chant)
    std::unique_ptr<Task> task = BotTestAccess::Make(bot, d, action);
    ASSERT_TRUE(task);
    const NavEdge& jump = g.Edges()[static_cast<std::size_t>(take.mSwap - 1)];
    BotTestAccess::Put(bot, jump.mX - 75, 795);
    BotTestAccess::FaceLeft(bot, false);
    const TaskStep step = task->Next(bot, "");
    ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(step.mPrim.mKind, Prim::Kind::eRunJump);
    EXPECT_EQ(step.mPrim.mX, jump.mX);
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
        in.mIsAe = false;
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
        in.mIsAe = false;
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

// AO, saving them: a follower that steps off the end of its floor falls on at its walk and lands further out than Abe's own fall
// of that edge (AoFollowerLandX). The Stock Yards' path 2, #10007 off the ledge's end at 5510,315 came down at ~5578 onto
// Mine#8014 of 5585,674, where his own fall lands at 5560.
TEST(BotAoSaves, AFollowerSteppingOffItsFloorLandsFurtherOutTheFurtherItFalls)
{
    const auto landX = [](s32 belowY) -> s32
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mFallForgive = 240;
        in.mLines.push_back(Line(250, 315, 523, 315, 0));
        in.mLines.push_back(Line(belowY > 500 ? 472 : 540, belowY, 700, belowY, 0));
        NavGraph g;
        g.Build(in);
        s32 x = Domain::kNoLanding;
        for (const NavEdge& e : g.Edges())
        {
            if (g.Nodes()[static_cast<std::size_t>(e.mFrom)].mY == 315 && e.mKind == EdgeKind::eFall && Domain::AoFollowerLandX(g, e) != Domain::kNoLanding)
            {
                x = Domain::AoFollowerLandX(g, e);
            }
        }
        return x;
    };
    const s32 deep = landX(674);
    EXPECT_GE(deep, 570);
    EXPECT_LE(deep, 592);
    const s32 shallow = landX(600);
    EXPECT_NE(shallow, Domain::kNoLanding);
    EXPECT_LT(shallow, deep);
}

// AO, saving them: a ledge with a way down off each end onto the screen below. The nearer end lands a follower on a live mine
// (AoFollowerLandsOnBomb): it is led off the other end, as long as the mine is there. The Stock Yards' path 2: #10007 was led off the
// east end of the ledge of 4649..5523,315 onto Mine#8014 three times, dead each time; #9006 of the same ledge goes off its west end.
TEST(BotAoSaves, AFollowerIsLedOffTheEndOfItsFloorThatLandsItClearOfAMine)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(350, 315, 523, 315, 0));
    in.mLines.push_back(Line(472, 674, 640, 674, 0));
    in.mLines.push_back(Line(250, 375, 440, 375, 0));
    in.mLines.push_back(Line(250, 790, 760, 790, 0));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(490, 315, false);
    const s32 portal = g.NodeAt(330, 790, false);
    ASSERT_GE(mud, 0);
    ASSERT_GE(portal, 0);
    World world;
    Entity mine = MakeEntity(EntityKind::eMine, 20, 573, 651, 597, 674);
    mine.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(mine);
    const auto endX = [&g](s32 edge)
    { return edge < 0 ? -1 : g.Nodes()[static_cast<std::size_t>(g.Edges()[static_cast<std::size_t>(edge)].mFrom)].mX; };
    // (without the world, or with the mine blown (gone): the nearer, east end)
    const s32 near = Domain::AoScreenDropEdge(g, mud, portal);
    ASSERT_GE(near, 0);
    EXPECT_GT(endX(near), 490);
    ASSERT_TRUE(Domain::AoFollowerLandsOnBomb(g, world, g.Edges()[static_cast<std::size_t>(near)]));
    // (the mine there: off the west end, onto the floor of 375 on the same screen, so no call off a screen's drop: led as any other)
    EXPECT_EQ(Domain::AoScreenDropEdge(g, mud, portal, &world), -1);
    world.mEntities[0].mGone = true;
    EXPECT_GT(endX(Domain::AoScreenDropEdge(g, mud, portal, &world)), 490);
}


// AO, saving them: a bird portal gone into from cells before it, with a mine on a cell between: that mine wanted blown first
// (PortalRunUpMines), and nothing wanted once it is. Not for the cells past the mine. The Stock Yards' path 3, the portal at
// 4637 gone into from 4511 and 4536 over Mine#2008 at 4587: 12 deaths at 4561 in every case.
TEST(BotAoSaves, APortalEnteredOverALiveMineWantsItBlownFirst)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 795, 760, 795, 0));
    in.mLines.push_back(Line(250, 315, 700, 315, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 625, 735, 649, 795);
    portal.mDir = 0;
    portal.mDestCamera = 7;
    in.mFeatures.push_back(portal);
    NavFeature exit = Feature(FeatureKind::ePortalExit, 280, 255, 304, 315);
    exit.mCamera = 7;
    in.mFeatures.push_back(exit);
    NavFeature mine = Feature(FeatureKind::eHazard, 578, 771, 602, 795);
    mine.mSwitch = World::HazardSwitch(8);
    in.mFeatures.push_back(mine);
    NavGraph g;
    g.Build(in);
    World world;
    s32 over = 0;
    s32 past = 0;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind != EdgeKind::ePortal)
        {
            continue;
        }
        const s32 x = g.Nodes()[static_cast<std::size_t>(e.mFrom)].mX;
        const std::vector<s32> mines = Domain::PortalRunUpMines(g, world, e);
        if (x < 578)
        {
            over++;
            EXPECT_EQ(mines, std::vector<s32>{World::HazardSwitch(8)}) << x;
        }
        else
        {
            past++;
            EXPECT_TRUE(mines.empty()) << x;
        }
    }
    EXPECT_GT(over, 0);
    // (blown: nothing wanted)
    world.mGatesGone[World::HazardSwitch(8)] = 1;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::ePortal)
        {
            EXPECT_TRUE(Domain::PortalRunUpMines(g, world, e).empty());
        }
    }
}

// AO, saving them: two Mudokons on a ledge over the floor of their portal. The east end, nearer the portal, lands a follower on a
// mine, so both are led off the west end (AoFollowerLandsOnBomb). The one nearer the portal as the crow flies has the longer way
// round (AoWayDetour): its rescue is the dearer, and the other goes first. The Stock Yards' path 2: #10007 (5474) was taken before
// #9006 (4674) for its 225 to portal 8015, and #9006 was left for a second trip past a Slig the first one woke.
TEST(BotAoSaves, ARescueLedTheLongWayRoundCostsItsWay)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(350, 315, 523, 315, 0));
    in.mLines.push_back(Line(472, 674, 640, 674, 0));
    in.mLines.push_back(Line(250, 375, 440, 375, 0));
    in.mLines.push_back(Line(250, 790, 760, 790, 0));
    NavGraph g;
    g.Build(in);
    const auto rescueCosts = [&g](bool mined, s32& near, s32& far)
    {
        World world;
        if (mined)
        {
            Entity mine = MakeEntity(EntityKind::eMine, 20, 573, 651, 597, 674);
            mine.mSwitch = World::HazardSwitch(20);
            world.mEntities.push_back(mine);
        }
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 478, 291, 502, 315));
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1008, 378, 291, 402, 315));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 600, 766, 624, 790);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const s32 abe = g.NodeAt(440, 315, false);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        near = -1;
        far = -1;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName == "Rescue Mudokon#1007 via BirdPortal#1011")
            {
                near = a.mCost;
            }
            if (a.mName == "Rescue Mudokon#1008 via BirdPortal#1011")
            {
                far = a.mCost;
            }
        }
    };
    s32 near = 0;
    s32 far = 0;
    rescueCosts(true, near, far);
    ASSERT_GT(near, 0);
    ASSERT_GT(far, 0);
    EXPECT_GT(near, far);
    // (no mine: off the east end, the nearer as before)
    rescueCosts(false, near, far);
    ASSERT_GT(near, 0);
    EXPECT_LT(near, far);
}

// AO, saving them: one Mudokon has stepped off the end of a ledge he has no near way back up onto, and another is still on that
// ledge: that one is sent off the same end too before he goes down (AoLeftOnFloor). Not one following, gone, or on another floor.
// The Stock Yards' path 2: #9006 sent down off the ledge of 315 and #10007 left there, fetched later by a second crossing of the
// 800 floor past the Slig woken there, deaths and a rescue lost.
TEST(BotAoSaves, AnotherMudokonLeftOnTheFloorAFollowerSteppedOffIsSentDownToo)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(350, 315, 523, 315, 0));
    in.mLines.push_back(Line(250, 375, 440, 375, 0));
    in.mLines.push_back(Line(250, 790, 760, 790, 0));
    NavGraph g;
    g.Build(in);
    s32 drop = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Edges().size()); i++)
    {
        const NavEdge& e = g.Edges()[static_cast<std::size_t>(i)];
        if (e.mKind == EdgeKind::eFall && g.Nodes()[static_cast<std::size_t>(e.mFrom)].mY == 315 && g.Nodes()[static_cast<std::size_t>(e.mTo)].mY == 375)
        {
            drop = i;
        }
    }
    ASSERT_GE(drop, 0);
    const NavEdge& e = g.Edges()[static_cast<std::size_t>(drop)];
    const NavGraph::EdgeCost any = [](const NavEdge& w) -> s32
    { return w.mCost; };
    const auto mudAt = [](u32 id, s32 x, s32 y)
    {
        Entity m = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 24, x + 12, y);
        m.mLive = true;
        m.mLiveX = x;
        m.mLiveY = y;
        return m;
    };
    const auto left = [&](const Entity& other) -> u32
    {
        World world;
        Entity sent = mudAt(1, 330, 375);
        sent.mFollowing = true;
        world.mEntities.push_back(sent);
        world.mEntities.push_back(other);
        const Entity* got = RescueTask::AoLeftOnFloor(world, g, world.mEntities[0], e.mFrom, e.mTo, any);
        return got ? got->mId : 0;
    };
    EXPECT_EQ(left(mudAt(2, 490, 315)), 2u);
    // (off his screen: where it was last seen)
    Entity unseen = mudAt(2, 490, 315);
    unseen.mLive = false;
    EXPECT_EQ(left(unseen), 2u);
    Entity following = mudAt(2, 490, 315);
    following.mFollowing = true;
    EXPECT_EQ(left(following), 0u);
    Entity gone = mudAt(2, 490, 315);
    gone.mGone = true;
    EXPECT_EQ(left(gone), 0u);
    EXPECT_EQ(left(mudAt(2, 500, 790)), 0u);
    // (a near way back up: he goes down after it as before)
    World world;
    world.mEntities.push_back(mudAt(1, 330, 375));
    world.mEntities.push_back(mudAt(2, 490, 315));
    EXPECT_EQ(RescueTask::AoLeftOnFloor(world, g, world.mEntities[0], e.mFrom, e.mFrom, any), nullptr);
}

// AO, saving them: before leaving a path, the Mudokons whose own rescue was tried and failed and that have no way to them now
// are the ones tried again (Bot::AoFailedRescuesLeft). RuptureFarms' path 15: #11005's rescue failed, its floor's way ruled out
// by a drill's wait, and it was left behind at the way out.
TEST(BotAoSaves, MudokonsWhoseRescueFailedAreTriedAgainBeforeLeaving)
{
    World world;
    const auto mud = [](u32 id)
    {
        Entity m = MakeEntity(EntityKind::eMudokon, id, 100, 100, 124, 124);
        return m;
    };
    world.mEntities.push_back(mud(11005));
    world.mEntities.push_back(mud(11012));
    Entity gone = mud(11013);
    gone.mGone = true;
    world.mEntities.push_back(gone);
    std::map<std::string, s32> failed{{"Rescue Mudokon#11005 via BirdPortal#12000", 2}, {"Rescue Mudokon#110 via BirdPortal#1", 1}, {"Rescue Mudokon#11013 via BirdPortal#12000", 1}};
    const auto none = [](u32) { return false; };
    EXPECT_EQ(Bot::Bot::AoFailedRescuesLeft(world, failed, none), std::vector<u32>{11005});
    // (one with a way to it now is gone for as it is)
    EXPECT_TRUE(Bot::Bot::AoFailedRescuesLeft(world, failed, [](u32 id) { return id == 11005; }).empty());
    failed.clear();
    EXPECT_TRUE(Bot::Bot::AoFailedRescuesLeft(world, failed, none).empty());
}

// (AE: a walk at a low ceiling's edge that crouches him, and up that stands him again, over and over: stuck in x, but he can stand,
// so never rolled on under the ceiling. The Brewery's Zulag 1, a sneak from 787 to 887 by the crawl to 1012: crouched at 862,
// rolled to 887 where he can't stand, and shot there with up held. Only up held while he stays crouched is a low ceiling.)
TEST(BotPilot, ACrouchThatStandsAgainIsNotRolledOn)
{
    AbeState abe;
    abe.mX = 862;
    abe.mY = 460;
    abe.mMove = Move::eIdle;
    abe.mOnGround = true;
    abe.mValid = true;
    Pilot pilot;
    pilot.Start(Prim::MoveTo(887, Gait::eSneak), abe);
    bool rolled = false;
    for (s32 i = 0; i < 40; i++)
    {
        u32 bits = 0;
        if (pilot.Step(abe, bits) != PilotStatus::eRunning)
        {
            break;
        }
        const bool crouched = abe.mMove == Move::eCrouch;
        rolled = rolled || (crouched && (bits & Btn::eRight) != 0);
        // (the game: crouched, up stands him; stood, the way on crouches him again, and he stays at 862)
        if (crouched && (bits & Btn::eUp) != 0)
        {
            abe.mMove = Move::eIdle;
        }
        else if (!crouched && (bits & Btn::eRight) != 0)
        {
            abe.mMove = Move::eCrouch;
        }
    }
    EXPECT_FALSE(rolled);
    EXPECT_EQ(abe.mX, 862);
}

// AE brewery path 9 (Zulag 11), A1: a goal or a use is given up only in favour of something. With no other goal and no way out
// that has a plan, giving it up leaves nothing to do, which was the STUCK of the full run's second visit.
TEST(BotGiveUp, ANoGoalIsGivenUpWhenNothingElseHasAPlan)
{
    EXPECT_FALSE(::Bot::Bot::MayGiveUp(0, false));
    EXPECT_TRUE(::Bot::Bot::MayGiveUp(1, false));
    EXPECT_TRUE(::Bot::Bot::MayGiveUp(0, true));
    EXPECT_TRUE(::Bot::Bot::MayGiveUp(2, true));
}

// A2: a use after which a flying Slig was seen to go is not done over and over (a spawner's lever: its flier dies each time); the
// Mines' wheels, whose switch is back with nothing seen to cause it, are still given up on the sixth.
TEST(BotGiveUp, AUseWhoseEffectWasSeenTakenBackIsNotDoneOverAndOver)
{
    ::Bot::Bot lever;
    s32 most = 0;
    for (s32 i = 0; i < 25; i++)
    {
        most = std::max(most, lever.CountUse("0/9 Use #1004 on"));
        lever.NoteFlierSeenGone();
    }
    EXPECT_EQ(most, 1);
    ::Bot::Bot wheel;
    s32 count = 0;
    for (s32 i = 0; i < 6; i++)
    {
        count = wheel.CountUse("4/4 Use #21001 on");
    }
    EXPECT_EQ(count, 6);
    // a flier gone in between starts the count again; one gone before the first count does not matter
    wheel.NoteFlierSeenGone();
    EXPECT_EQ(wheel.CountUse("4/4 Use #21001 on"), 1);
}

// A3: what a path cost on a visit is forgotten when it is come into anew: the goals given up in it, the uses counted
TEST(BotGiveUp, ThePriceOfAVisitIsForgottenOnComingIntoThePathAnew)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    BotTestAccess::GiveUpGoal(bot, 5000);
    for (s32 i = 0; i < 5; i++)
    {
        bot.CountUse("0/0 Use #1004 on");
    }
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 5000));
    bot.ForgetVisit(0, 0);
    EXPECT_FALSE(BotTestAccess::GivenUp(bot, 0, 5000));
    EXPECT_EQ(bot.CountUse("0/0 Use #1004 on"), 1);
}

// AE brewery path 9, B5 (with the lever giving another): a flying Slig a spawner's lever replaces is spent on a foe when no place out of
// its fire meets it: the nearest place that meets it is found with no fire rule, and none when the rule is kept.
TEST(BotFlier, FlierSpendsItselfOnAFoeWhenItsLeverGivesAnother)
{
    s32 x = 0;
    s32 y = 0;
    const auto nothingSafe = [](s32, s32)
    { return false; };
    // (no place out of its fire: kept to the rule, none; spent, the place that meets it)
    EXPECT_FALSE(::Bot::FlierFlight::FoeAmbushPlace(2490, 1126, true, [](s32, s32) { return true; }, x, y, nothingSafe));
    // (spent only when the flier is a spawner's and no safe place was found: not one whose lever gives no other, nor with a safe place)
    EXPECT_TRUE(::Bot::Bot::FlierMaySpend(true, true));
    EXPECT_FALSE(::Bot::Bot::FlierMaySpend(false, true));
    EXPECT_FALSE(::Bot::Bot::FlierMaySpend(true, false));
    EXPECT_TRUE(::Bot::FlierFlight::FoeAmbushPlace(2490, 1126, true, [](s32, s32) { return true; }, x, y));
    s32 frames = 0;
    s32 burst = 0;
    EXPECT_TRUE(::Bot::FlierFlight::GrenadeMeetsBox(x, y, false, 570, 2490, 1126, frames, burst));
}

TEST(BotFlier, NoFlierSpentWhenNoMoreCome)
{
    // the map's own flying Slig, of no spawner, is not spent; nor one with a place out of the foe's fire to go to
    EXPECT_FALSE(::Bot::Bot::FlierMaySpend(false, true));
    EXPECT_FALSE(::Bot::Bot::FlierMaySpend(true, false));
}

TEST(BotFlier, FoeKilledStaysOutOfThePlan)
{
    ::Bot::Bot bot;
    EXPECT_FALSE(bot.FoeKilled(7));
    bot.NoteFoeKilled(7);
    EXPECT_TRUE(bot.FoeKilled(7));
    EXPECT_FALSE(bot.FoeKilled(8));
    // a foe of no entity (a spawner's) is never taken for killed by another's id
    EXPECT_FALSE(bot.FoeKilled(0));
}

// An errand to bomb Sligs with a spawner's flying Slig deals with a foe by the fire rules too, not by the plain pick; an orb's does not
TEST(BotFlier, AnErrandOfASpawnersFlierAppliesTheFireRules)
{
    EXPECT_FALSE(::Bot::FlierBombTask::FireRulesApplyTo(false, false, false));
    EXPECT_TRUE(::Bot::FlierBombTask::FireRulesApplyTo(false, true, false));
    EXPECT_TRUE(::Bot::FlierBombTask::FireRulesApplyTo(true, false, false));
    EXPECT_FALSE(::Bot::FlierBombTask::FireRulesApplyTo(false, true, true));
}

// B7: a hop is not begun while the Slig of the background is near the end of its beat: the time it keeps its back is the least of the
// time seen and the walk to where its last run that way ended. (Zulag 11's Slig at 1602 facing left, its beat end at 1584: 15 frames
// by the walk (5 frames for 6 px, measured), though 317 by the time.)
TEST(BotFlier, HopNotBegunWhenTheBackgroundSligTurnsInsideIt)
{
    const s32 hop = ::Bot::FlierBombTask::HopMargin(115 / 3 + 10, 0);
    EXPECT_EQ(::Bot::FlierBombTask::BackLeft(true, 375, 58, false, 1602, 0), 317);
    EXPECT_LT(::Bot::FlierBombTask::BackLeft(true, 375, 58, true, 1602, 1584), hop);
    // far from where its runs end: the time decides
    EXPECT_GE(::Bot::FlierBombTask::BackLeft(true, 375, 58, true, 1900, 1584), hop);
    // a time not seen whole: the walk alone; none known: -1
    EXPECT_EQ(::Bot::FlierBombTask::BackLeft(false, 375, 58, true, 1602, 1584), 15);
    EXPECT_EQ(::Bot::FlierBombTask::BackLeft(false, -1, 58, false, 1602, 0), -1);
}

// Zulag 11's tunnel and the shaft by it (the trace of the throw from 1346,530 to the left at f1048645, frames after the grenade was made)
static std::vector<::Bot::NavLine> TunnelLines()
{
    std::vector<::Bot::NavLine> lines;
    ::Bot::NavLine wall;
    // (the tunnel's left wall, which faces right: a wall the grenade going left comes up against)
    wall.mX1 = wall.mX2 = 1325;
    wall.mY1 = 420;
    wall.mY2 = 540;
    wall.mType = 1;
    lines.push_back(wall);
    ::Bot::NavLine floor;
    floor.mX1 = 1300;
    floor.mX2 = 1500;
    floor.mY1 = floor.mY2 = 880;
    floor.mType = 0;
    lines.push_back(floor);
    return lines;
}

// The foe's closed track (lines 38..46: down the lift shaft, right along the bottom, up the right shaft, left along the top), each line
// to the next
static std::vector<::Bot::NavLine> RoundLines(bool closed, s32 firstIndex = 0)
{
    static const s32 kPts[8][2] = {{1221, 588}, {1193, 712}, {1211, 861}, {1347, 859}, {1399, 834}, {1397, 642}, {1423, 582}, {1345, 572}};
    std::vector<::Bot::NavLine> lines;
    for (s32 i = 0; i < 8; i++)
    {
        ::Bot::NavLine l;
        l.mX1 = kPts[i][0];
        l.mY1 = kPts[i][1];
        l.mX2 = kPts[(i + 1) % 8][0];
        l.mY2 = kPts[(i + 1) % 8][1];
        l.mType = 8;
        l.mNext = (i + 1 < 8 || closed) ? firstIndex + (i + 1) % 8 : -1;
        lines.push_back(l);
    }
    return lines;
}

TEST(BotFlier, AGrenadeThrownAtATunnelWallComesBackAndFallsBesideIt)
{
    std::vector<std::pair<s32, s32>> path;
    const bool burst = ::Bot::FlierFlight::GrenadePath(TunnelLines(), 1346, 530, true, 570, 120, path);
    ASSERT_GE(path.size(), 30u);
    // the trace: the first frame 1340,520; at the wall 1325,511 after 4; 1354,546 after 14; 1395,763 after 28
    EXPECT_NEAR(path[0].first, 1340, 2);
    EXPECT_NEAR(path[0].second, 520, 2);
    EXPECT_NEAR(path[3].first, 1325, 2);
    EXPECT_NEAR(path[3].second, 511, 3);
    EXPECT_NEAR(path[13].first, 1354, 4);
    EXPECT_NEAR(path[13].second, 546, 4);
    EXPECT_NEAR(path[27].first, 1395, 6);
    EXPECT_NEAR(path[27].second, 763, 6);
    // and on to burst on the floor under the shaft
    EXPECT_TRUE(burst);
    EXPECT_EQ(path.back().second, 880);
    // with no wall it goes on to the left
    std::vector<std::pair<s32, s32>> open;
    ::Bot::FlierFlight::GrenadePath({}, 1346, 530, true, 570, 28, open);
    EXPECT_LT(open[27].first, 1250);
}

TEST(BotFlier, AFoeOnALoopWithNoBoundsComesRoundLikeAClock)
{
    const auto lines = RoundLines(true);
    std::vector<::Bot::FlierFlight::FoePose> poses;
    // on the bottom going right, drawn 20 under its point
    ASSERT_TRUE(::Bot::FlierFlight::FoeRound(lines, 1270, 880, 6 * 256, 0, false, 6, 400, poses));
    EXPECT_FALSE(poses[0].mLeft);
    // up the right shaft after the bottom: 77 + 58 px along, then 192 up: at 36 frames it is high on the shaft, x 1397..1399
    EXPECT_NEAR(poses[36].mX, 1398, 3);
    EXPECT_LT(poses[36].mY, 760);
    // it faces left on the top leg (dx < 0) and right on the bottom one
    bool left = false;
    for (const auto& p : poses)
    {
        left = left || (p.mLeft && p.mY < 600 && p.mX > 1300);
    }
    EXPECT_TRUE(left);
    // one lap on it is where it was: the track is 7 lines of about 156 frames
    s32 back = -1;
    for (s32 i = 100; i < 300; i++)
    {
        if (std::abs(poses[static_cast<size_t>(i)].mX - poses[0].mX) <= 6 && std::abs(poses[static_cast<size_t>(i)].mY - poses[0].mY) <= 6)
        {
            back = i;
            break;
        }
    }
    EXPECT_GT(back, 120);
    EXPECT_LT(back, 190);
    // not one that stands, nor on a track that ends, and a Slig bound near an end is a pause
    EXPECT_FALSE(::Bot::FlierFlight::FoeRound(lines, 1270, 880, 0, 0, false, 6, 400, poses));
    EXPECT_FALSE(::Bot::FlierFlight::FoeRound(RoundLines(false), 1270, 880, 6 * 256, 0, false, 6, 400, poses));
    const std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>> none;
    EXPECT_FALSE(::Bot::FlierFlight::TrackBounded(lines, none, false));
    const std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>> near = {{{1340, 850}, {1360, 870}}};
    EXPECT_TRUE(::Bot::FlierFlight::TrackBounded(lines, near, false));
    const std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>> far = {{{3000, 1400}, {3100, 1450}}};
    EXPECT_FALSE(::Bot::FlierFlight::TrackBounded(lines, far, false));
}

TEST(BotFlier, ThrownFromTheTunnelItMeetsTheFoeClimbingTheShaft)
{
    auto lines = TunnelLines();
    for (const auto& l : RoundLines(true, static_cast<s32>(lines.size())))
    {
        lines.push_back(l);
    }
    const auto meets = [&](s32 drawnX, s32 drawnY, s32 shift, const std::vector<std::pair<s32, s32>>& muds)
    {
        std::vector<::Bot::FlierFlight::FoePose> poses;
        if (!::Bot::FlierFlight::FoeRound(lines, drawnX, drawnY, 6 * 256, 0, false, 6, 200, poses))
        {
            return false;
        }
        s32 mf = 0, mx = 0, my = 0;
        return ::Bot::FlierFlight::ThrowMeetsRound(lines, 1346, 530, true, poses, shift, muds, mf, mx, my);
    };
    const std::vector<std::pair<s32, s32>> nobody;
    // the foe at 1270 on its bottom leg when thrown: met, with 3 frames either way
    EXPECT_TRUE(meets(1270, 880, 0, nobody));
    EXPECT_TRUE(meets(1270, 880, -3, nobody));
    EXPECT_TRUE(meets(1270, 880, 3, nobody));
    // too soon: it is on the lift shaft's way down (1193 .. 1211) 45 frames from the shaft's foot: the grenade is there first
    EXPECT_FALSE(meets(1211, 880, -20, nobody));
    // too late: 5 frames up the right shaft
    EXPECT_FALSE(meets(1399, 820, 0, nobody));
    // a Mudokon by the floor the grenade bursts on if it is not met (the shaft's foot): no throw; one far off: a throw
    EXPECT_FALSE(meets(1270, 880, 0, {{1405, 885}}));
    // one in the blast where it meets the foe (the shaft, 25 under the burst): no throw either
    EXPECT_FALSE(meets(1270, 880, 0, {{1405, 815}}));
    EXPECT_TRUE(meets(1270, 880, 0, {{1287, 884}}));
}

// The leg to a lever the foe on its round guards starts as it turns its back (it sees him only facing his side on his screen), not when
// it is 150 past the lever: loop of eight lines facing left on the top leg and the left shaft, right on the others; a leg from 1500
// to 1600 by it (east of everything) is seen whenever it faces right
TEST(BotFlier, TheLegToALeverStartsAsTheFoeTurnsItsBack)
{
    auto lines = RoundLines(true, 0);
    std::vector<::Bot::FlierFlight::FoePose> poses;
    // from the bottom going right, 3 laps
    ASSERT_TRUE(::Bot::FlierFlight::FoeRound(lines, 1270, 880, 6 * 256, 0, false, 6, 480, poses));
    const auto oneCam = [](s32, s32) { return 1; };
    const s32 start = ::Bot::FlierFlight::FirstUnseenStart(lines, poses, 1500, 700, 1600, 700, 5, 20, 150, oneCam);
    ASSERT_GE(start, 1);
    // not at once: it faces right then; and from the start it faces left the whole leg
    EXPECT_TRUE(poses[0].mLeft == false);
    for (s32 t = 0; t <= 20 + 20 + 5; t++)
    {
        EXPECT_TRUE(poses[static_cast<size_t>(start + t)].mLeft);
    }
    // a lever west of the whole loop is seen when it faces left, and a leg that is out of its screen is never seen
    const auto twoCams = [](s32 x, s32) { return x > 1450 ? 2 : 1; };
    EXPECT_EQ(::Bot::FlierFlight::FirstUnseenStart(lines, poses, 1500, 700, 1600, 700, 5, 20, 150, twoCams), 0);
    // none when no frame in the window does: a lap is 150 and the leg is as long as the rest of it
    EXPECT_EQ(::Bot::FlierFlight::FirstUnseenStart(lines, poses, 1500, 700, 1600, 700, 5, 400, 150, oneCam), -1);
}

// A burst of a Slig of the background is not aimed: its first bullets pass him, and the time to be in cover is from its first look to
// the first that can touch (Zulag 11, 8b)
TEST(BotFlier, ABackgroundSligsBulletsStepInFromSixtyFourOff)
{
    // 5 shots, delay 4: the third from last is the first that can touch him, 5 frames each
    EXPECT_EQ(Bot::FlierFlight::ZBulletBonus(4, 5), 4 + 15);
    // 3 shots: the first, with delay 30
    EXPECT_EQ(Bot::FlierFlight::ZBulletBonus(30, 3), 30 + 5);
    // 1 shot: its own
    EXPECT_EQ(Bot::FlierFlight::ZBulletBonus(0, 1), 5);
}

TEST(BotFlier, ALegLongerThanTheSligsBackIsFlownWhenCoverComesBeforeTheFirstBulletThatTouches)
{
    // back 37 frames, leg 52, delay 4, 5 shots: flown; a leg of 62: waits
    EXPECT_TRUE(Bot::FlierFlight::ZLegFits(37, 52, 4, 5));
    EXPECT_FALSE(Bot::FlierFlight::ZLegFits(37, 62, 4, 5));
    // not known: not flown
    EXPECT_FALSE(Bot::FlierFlight::ZLegFits(-1, 10, 4, 5));
}

TEST(BotFlier, NoHoldInTheOpenOnAScreenWithASligOfTheBackground)
{
    const std::vector<Bot::FlierFlight::CoverBox> covers{{2141, 1297 - 23, 2188, 1403 + 8}};
    // in the open with a Slig on the screen: no
    EXPECT_FALSE(Bot::FlierFlight::HoldAllowedOnScreen(true, covers, 2036, 1370, 28, 27, 12));
    // wholly in the cover: yes
    EXPECT_TRUE(Bot::FlierFlight::HoldAllowedOnScreen(true, covers, 2165, 1350, 10, 27, 12));
    // no Slig: yes
    EXPECT_TRUE(Bot::FlierFlight::HoldAllowedOnScreen(false, covers, 2036, 1370, 28, 27, 12));
}

TEST(BotFlier, TheNearerLeverOfAFlyingSligIsPulledFirst)
{
    // made at 762,460: Lever#2005 in the upper screen, Lever#9005 far below and to the right
    const s32 near = Bot::Domain::FlierErrandCost(762, 460, 1337, 460);
    const s32 far = Bot::Domain::FlierErrandCost(762, 460, 2008, 1177);
    EXPECT_LT(near, far);
    EXPECT_GE(near, 700);
}

// The crossing of the screens of Zulag 11's Sligs of the background (8c)
TEST(BotFlier, AStopHasItsWholeBoxInACover)
{
    using Bot::FlierFlight;
    const FlierFlight::CoverBox crate{1411, 1300, 1534, 1470};
    // the whole box 31 either side, 36 over, 13 under inside it
    EXPECT_TRUE(FlierFlight::ZStopOk(crate, 1470, 1400));
    // 1 px of the box out at the left, or under
    EXPECT_FALSE(FlierFlight::ZStopOk(crate, 1411 + 31, 1400));
    EXPECT_FALSE(FlierFlight::ZStopOk(crate, 1470, 1470 - 13));
    // the column's lower cover: too high is out
    const FlierFlight::CoverBox column{2115, 1274, 2214, 1411};
    EXPECT_FALSE(FlierFlight::ZStopOk(column, 2164, 1300));
    EXPECT_TRUE(FlierFlight::ZStopOk(column, 2164, 1340));
}

TEST(BotFlier, AStopIsAimedAtEightInside)
{
    using Bot::FlierFlight;
    const FlierFlight::CoverBox crate{1411, 1300, 1534, 1470};
    s32 x = 0;
    s32 y = 0;
    // towards a place far to the right: 8 in from the edge of the places that are stops, which are themselves inside
    FlierFlight::ZAim(crate, 5000, 1400, x, y);
    EXPECT_EQ(x, 1534 - 31 - 3 - 8);
    EXPECT_TRUE(FlierFlight::ZStopOk(crate, x, y));
    // a cover narrow for his box: its middle
    const FlierFlight::CoverBox narrow{1000, 1300, 1074, 1470};
    FlierFlight::ZAim(narrow, 5000, 1400, x, y);
    EXPECT_EQ(x, (1000 + 31 + 3 + 1074 - 31 - 3) / 2);
}

TEST(BotFlier, TheCrossingHoldsFliesOrLooks)
{
    using Bot::FlierFlight;
    FlierFlight::ZCrossIn in;
    in.mOpenFrames = 41;
    // the Sligs give 61: flies; give 10: holds
    in.mBack = 61;
    EXPECT_EQ(FlierFlight::ZCross(in), FlierFlight::ZMove::eFly);
    in.mBack = 10;
    EXPECT_EQ(FlierFlight::ZCross(in), FlierFlight::ZMove::eHold);
    // the next screen's Slig in the map only, and its edge 5 px on: looks, whatever the time
    in.mUnseenAhead = true;
    in.mEdgeDist = 5;
    EXPECT_EQ(FlierFlight::ZCross(in), FlierFlight::ZMove::eLook);
    // the edge far: by the time the Sligs known give
    in.mEdgeDist = 60;
    in.mBack = 100000;
    EXPECT_EQ(FlierFlight::ZCross(in), FlierFlight::ZMove::eFly);
    // cover to cover: flies
    FlierFlight::ZCrossIn near;
    near.mBack = -1;
    EXPECT_EQ(FlierFlight::ZCross(near), FlierFlight::ZMove::eFly);
    // a lever's leg: as the other flying Slig turns
    FlierFlight::ZCrossIn lever;
    lever.mOpenFrames = 60;
    lever.mBack = 100000;
    lever.mFoeGo = 0;
    EXPECT_EQ(FlierFlight::ZCross(lever), FlierFlight::ZMove::eHold);
    lever.mFoeGo = 1;
    EXPECT_EQ(FlierFlight::ZCross(lever), FlierFlight::ZMove::eFly);
}

TEST(BotFlier, ALegBegunIsFlownOnWhenTheSligTurns)
{
    using Bot::FlierFlight;
    FlierFlight::ZCrossIn in;
    in.mOpenFrames = 50;
    in.mBack = -1;
    EXPECT_EQ(FlierFlight::ZCross(in), FlierFlight::ZMove::eHold);
    in.mLegBegun = true;
    EXPECT_EQ(FlierFlight::ZCross(in), FlierFlight::ZMove::eFly);
}

TEST(BotFlier, TheRouteFromCoverToCoverIsTheCheapestWay)
{
    using Bot::FlierFlight;
    // 0 here, 1 the goal, 2 and 3 stops: 0-2-3-1 costs 30+30+30, the direct leg 0-1 does not exist, 0-3 costs 200
    const auto cost = [](s32 a, s32 b) -> s32
    {
        if (a == 0 && b == 2)
        {
            return 30;
        }
        if (a == 2 && b == 3)
        {
            return 30;
        }
        if (a == 3 && b == 1)
        {
            return 30;
        }
        if (a == 0 && b == 3)
        {
            return 200;
        }
        return -1;
    };
    const std::vector<s32> way = FlierFlight::ZRoute(4, 0, 1, cost);
    ASSERT_EQ(way.size(), 4u);
    EXPECT_EQ(way[1], 2);
    EXPECT_EQ(way[2], 3);
    EXPECT_TRUE(FlierFlight::ZRoute(4, 1, 0, cost).empty());
}

TEST(BotFlier, ALegLongerThanTheLeastBackIsFlownOnlyForWantOfStops)
{
    using Bot::FlierFlight;
    // 240 px in the open (80 frames) in one leg costs more than three legs of 80 px each with a stop between
    EXPECT_GT(FlierFlight::ZLegCost(385, 240), 3 * FlierFlight::ZLegCost(130, 80));
    // and a short leg is the cheaper of two of the same length
    EXPECT_LT(FlierFlight::ZLegCost(100, 60), FlierFlight::ZLegCost(100, 90));
}

// A leg that goes nowhere (Zulag 11: pressed against a ledge at 1231,1130 for 6000 frames, begun again every 513) is dropped, and the
// way is looked for again with the cells it was pressed against shut
TEST(BotFlier, ALegWithNoProgressIsDropped)
{
    using Bot::FlierFlight;
    EXPECT_TRUE(FlierFlight::ZNoProgress(3, 120));
    EXPECT_FALSE(FlierFlight::ZNoProgress(3, 119));
    EXPECT_FALSE(FlierFlight::ZNoProgress(40, 120));
}

TEST(BotFlier, ACellShutAfterNoProgressMakesTheWayGoAround)
{
    using Bot::FlierFlight;
    const Bot::NavInput in = FlierColumn();
    std::vector<std::pair<s32, s32>> first;
    ASSERT_TRUE(Bot::Domain::FlierWay(in, false, 200, 600, 100, 300, nullptr, first));
    ASSERT_GE(first.size(), 2u);
    // pressed against the way's first step: shut the cell on the way to it
    const s32 dx = first[0].first - 200;
    const s32 dy = first[0].second - 600;
    const bool alongX = std::abs(dx) >= std::abs(dy);
    const std::vector<Bot::NavLine> shut = FlierFlight::ZBlockLines(200, 600, alongX ? (dx < 0 ? -1 : 1) : 0, alongX ? 0 : (dy < 0 ? -1 : 1));
    ASSERT_EQ(shut.size(), 4u);
    std::vector<std::pair<s32, s32>> second;
    const bool found = Bot::Domain::FlierWay(in, false, 200, 600, 100, 300, &shut, second);
    EXPECT_TRUE(!found || second != first);
}

// The crossing's costs and stops (plan 2, 12.3): no flat step, a leg in the open only on the screens of its ends, a stop in the cell of its
// cover and clear of ceilings
TEST(BotFlier, ALegCostHasNoFlatStepOverTheLeastBack)
{
    using Bot::FlierFlight;
    // (no step: one px more past 135 costs 3 + 1 + 40, not 5000; and past 135 each px costs 40 more, so two legs of 120 beat one of 240)
    EXPECT_LT(FlierFlight::ZLegCost(100, 136) - FlierFlight::ZLegCost(100, 135), 100);
    EXPECT_LT(2 * FlierFlight::ZLegCost(120, 120), FlierFlight::ZLegCost(240, 240));
    EXPECT_LT(FlierFlight::ZLegCost(100, 135), FlierFlight::ZLegCost(100, 150));
}

TEST(BotFlier, ALegIsInTheOpenOnlyOnTheScreensOfItsEnds)
{
    using Bot::FlierFlight;
    EXPECT_TRUE(FlierFlight::ZOpenOnlyOnEnds({3, 4}, 3, 4));
    EXPECT_TRUE(FlierFlight::ZOpenOnlyOnEnds({}, 3, 4));
    EXPECT_FALSE(FlierFlight::ZOpenOnlyOnEnds({3, 7, 4}, 3, 4));
}

TEST(BotFlier, AStopIsInTheCellOfItsCoverAndClearOfCeilings)
{
    using Bot::FlierFlight;
    const FlierFlight::CoverBox column{2115, 1274, 2214, 1411};
    // the box's top at 1284 is in the cell over 1300: no cover there
    EXPECT_FALSE(FlierFlight::ZStopOkCell(column, 2164, 1320, 375, 260));
    EXPECT_TRUE(FlierFlight::ZStopOkCell(column, 2164, 1340, 375, 260));
    // the crate at 1411..1534 is the cover of cell 3 (its middle 1472): the lookup at x 1500 and over is in cell 4, which has a narrow piece of its own
    const FlierFlight::CoverBox crate{1411, 1300, 1534, 1470};
    EXPECT_TRUE(FlierFlight::ZStopOkCell(crate, 1467, 1435, 375, 260));
    EXPECT_FALSE(FlierFlight::ZStopOkCell(crate, 1501, 1435, 375, 260));
    const std::vector<Bot::NavLine> ceiling{Bot::NavLine{1900, 1340, 2000, 1340, 3}};
    EXPECT_FALSE(FlierFlight::ZStopClear(ceiling, 1968, 1348));
    EXPECT_TRUE(FlierFlight::ZStopClear(ceiling, 1968, 1387));
}

TEST(BotFlier, ACoverHasAPlaceAimedAtTheGoalAndOneAtWhereHeIs)
{
    using Bot::FlierFlight;
    const FlierFlight::CoverBox s6{1876, 1379, 2060, 1470};
    // from the left to a goal on the right: both ends of the cover
    const auto two = FlierFlight::ZAims(s6, 2008, 1173, 1786, 1399);
    ASSERT_EQ(two.size(), 2u);
    EXPECT_LT(two[1].first, two[0].first);
    // a narrow cover has one
    const FlierFlight::CoverBox narrow{1000, 1300, 1074, 1470};
    EXPECT_EQ(FlierFlight::ZAims(narrow, 5000, 1400, 0, 1400).size(), 1u);
}

TEST(BotFlier, TheOtherFliersBackIsNoLeaveToFlyPastASligThatFacesHim)
{
    using Bot::FlierFlight;
    FlierFlight::ZCrossIn lever;
    lever.mOpenFrames = 49;
    lever.mFoeGo = 1;
    // the Slig of the background: not known (-1) or too short (10): holds; long enough: flies
    lever.mBack = -1;
    EXPECT_EQ(FlierFlight::ZCross(lever), FlierFlight::ZMove::eHold);
    lever.mBack = 10;
    EXPECT_EQ(FlierFlight::ZCross(lever), FlierFlight::ZMove::eHold);
    lever.mBack = 100;
    EXPECT_EQ(FlierFlight::ZCross(lever), FlierFlight::ZMove::eFly);
    lever.mFoeGo = 0;
    EXPECT_EQ(FlierFlight::ZCross(lever), FlierFlight::ZMove::eHold);
}

// A flying Slig that sits on the lever's screen is met point-blank (Zulag 11: from 78 px, from above and at 25 px the grenades missed; hovering at
// 20..30 px its own grenade took both, 4 of 5)
TEST(BotFlier, AFlyingSligThatSitsIsMetAtTwentySixPxOnHisSide)
{
    using Bot::FlierFlight;
    EXPECT_FALSE(FlierFlight::FoeSits(3, 19));
    EXPECT_FALSE(FlierFlight::FoeSits(30, 100));
    EXPECT_TRUE(FlierFlight::FoeSits(3, 20));
    // he comes from the right of the foe at 1982,1141 (drawn): beside it at 2008, 4 over its y
    const std::pair<s32, s32> right = FlierFlight::MeetPlace(1982, 1141, 2060);
    EXPECT_EQ(right.first, 2008);
    EXPECT_EQ(right.second, 1137);
    EXPECT_EQ(FlierFlight::MeetPlace(1982, 1141, 1900).first, 1956);
}

// AO: what sets switch 70 ends the game, and that is the way out of the path too (as AE's Final Exit wheel is): with only the
// lever of switch 70 in reach, a plan for the way out is had. The Boardroom: #6003's rescue at the portal past the 3 UXBs,
// below falls with no way back to the door, was "no way out after 11 steps", and he was left.
TEST(BotDomain, AnAoLeverThatEndsTheGameIsAWayOut)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 520, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 8013, 400, 80, 474, 104);
    lever.mSwitch = 70;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    const Domain d = Domain::Build(g, world, NodeNear(g, 262, 100), nullptr, false, true);
    const Goap::Plan ended = Goap::Planner::Find(d.mStart, {{Key::kGameEnded, 1}}, d.mActions);
    ASSERT_TRUE(ended.mFound) << g.Text() + d.Text();
    EXPECT_TRUE(Goap::Planner::Find(d.mStart, {{Key::kExited, 1}}, d.mActions).mFound) << g.Text() + d.Text();
}
// AO save_all: once chased in a path (a pack of Paramites fed for a rescue is after him again as it has eaten: RescueTask notes it),
// a long floor is crossed at a run, not walked (Paramonian Temple path 2: walked 7683 to 7508 the pack got to the portal's screen)
// AO save_all: with a pack of Paramites up and about on his floor (eating the meat thrown for them, not chasing), the way to an open bird
// portal is a run into the running jump at its hop, not a walk and a stop: the meat is eaten in 220 frames from the first bite. Not with
// the pack still up its webs, one Paramite only, or in AE. The Paramonian Temple's path 2, Secret A: the way out after each rescue.
TEST(BotGoTo, WithAPackUpAndAboutOnHisFloorTheOpenPortalIsRunIntoAtAJump)
{
    const auto first = [](bool ae, s32 paramites, s32 brain)
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = ae;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        in.mLines.push_back(Line(1100, 213, 1900, 213, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 270, 289, 294, 313);
        portal.mDir = 1;
        portal.mDestPath = -1;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 1200, 189, 1224, 213);
        out.mCamera = 1;
        in.mFeatures.push_back(out);
        NavGraph probe;
        probe.Build(in);
        BotTestAccess::Set(bot, in, true, probe.Nodes()[NodeNear(probe, 410, 313)].mX, 313);
        RockAt open;
        open.mX = 282;
        open.mY = 300;
        BotTestAccess::TheWorld(bot).mPortalsOpen.push_back(open);
        for (s32 i = 0; i < paramites; i++)
        {
            ParamiteAt p = SeenParamite(1500 + 25 * i, brain);
            p.mY = 313;
            BotTestAccess::TheWorld(bot).mParamites.push_back(p);
        }
        const NavGraph& nav = bot.Nav();
        const s32 to = NodeNear(nav, 1400, 213);
        GoToTask task("through the portal", [to](s32 n)
                      { return n == to; });
        return task.Next(bot, "");
    };
    const TaskStep with = first(false, 2, 5);
    ASSERT_EQ(with.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(with.mPrim.mKind, Prim::Kind::eRunJump) << with.mPrim.Text();
    for (const TaskStep& other : {first(false, 1, 5), first(false, 0, 5), first(false, 2, 3), first(true, 2, 5)})
    {
        ASSERT_EQ(other.mKind, TaskStep::Kind::ePrim);
        EXPECT_NE(other.mPrim.mKind, Prim::Kind::eRunJump) << other.mPrim.Text();
    }
}

// AO save_all: with a pack of Paramites up and about on his floor a walk to a cell a few before an open bird portal does not stop there: it is
// the run into the running jump from where he is, as the portal's own step does from a stop. Not with one, not with them asleep, not in AE.
// The Paramonian Temple's path 2: from the chant at 7683 to 7583 and the stop there, 100 px in 40 frames of the pack's 220.
TEST(BotGoTo, WithAPackUpAndAboutAWalkToACellShortOfTheOpenPortalIsRunOnIntoItsJump)
{
    const auto first = [](bool ae, s32 paramites, s32 brain)
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = ae;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        in.mLines.push_back(Line(1100, 213, 1900, 213, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 270, 289, 294, 313);
        portal.mDir = 1;
        portal.mDestPath = -1;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 1200, 189, 1224, 213);
        out.mCamera = 1;
        in.mFeatures.push_back(out);
        NavGraph probe;
        probe.Build(in);
        BotTestAccess::Set(bot, in, true, probe.Nodes()[NodeNear(probe, 520, 313)].mX, 313);
        RockAt open;
        open.mX = 282;
        open.mY = 300;
        BotTestAccess::TheWorld(bot).mPortalsOpen.push_back(open);
        for (s32 i = 0; i < paramites; i++)
        {
            ParamiteAt p = SeenParamite(1500 + 25 * i, brain);
            p.mY = 313;
            BotTestAccess::TheWorld(bot).mParamites.push_back(p);
        }
        const NavGraph& nav = bot.Nav();
        const s32 to = NodeNear(nav, 420, 313);
        GoToTask task("to the cell before the portal", [to](s32 n)
                      { return n == to; });
        const TaskStep step = task.Next(bot, "");
        if (step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eRunJump)
        {
            // (and the step is done with the jump: the portal and what follows are the plan's next steps)
            EXPECT_EQ(task.Next(bot, "").mKind, TaskStep::Kind::eDone);
        }
        return step;
    };
    const TaskStep with = first(false, 2, 5);
    ASSERT_EQ(with.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(with.mPrim.mKind, Prim::Kind::eRunJump) << with.mPrim.Text();
    for (const TaskStep& other : {first(false, 1, 5), first(false, 0, 5), first(false, 2, 3), first(true, 2, 5)})
    {
        ASSERT_EQ(other.mKind, TaskStep::Kind::ePrim);
        EXPECT_NE(other.mPrim.mKind, Prim::Kind::eRunJump) << other.mPrim.Text();
    }
}

// AO save_all: a bird portal that lets him out on the floor of Paramites that team up (two of them on his level of the screen it comes
// out on) is crossed with a piece of meat in hand, spent on them as he lands (GoToTask::ArrivalFeedStep): not without, not in AE,
// not onto a floor with no pack. The Paramonian Temple's path 2, Secret A, each of the three trips in.
TEST(BotParamite, ABirdPortalOntoAPacksFloorIsCrossedWithMeatToSpend)
{
    const auto spend = [](bool ae, s32 paramites, bool awake = true, s32 shift = 0, s32 brain = 2)
    {
        NavInput in;
        in.mIsAe = ae;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 800, 313, 0));
        in.mLines.push_back(Line(1100, 213, 2700, 213, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 600, 289, 624, 313);
        portal.mDir = 0;
        portal.mDestPath = -1;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 1200, 189, 1224, 213);
        out.mCamera = 1;
        in.mFeatures.push_back(out);
        NavGraph g;
        g.Build(in);
        World world;
        for (s32 i = 0; i < paramites; i++)
        {
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9100 + i, 1500 + shift + 25 * i, 189, 1524 + shift + 25 * i, 213));
            ParamiteAt up = SeenParamite(1510 + shift + 25 * i, awake ? brain : 3);
            up.mY = 213;
            world.mParamites.push_back(up);
        }
        const s32 abe = g.NodeAt(312, 313, false, 30);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        s32 found = 0;
        s32 spent = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Cross portal", 0) == 0)
            {
                found++;
                spent = std::max(spent, a.mSpend.mKey == Key::kMeat ? a.mSpend.mValue : 0);
                // (the crossing that feeds them as he lands is what a rescue of that floor from the sack asks for when he is on it already)
                bool arrival = false;
                for (const Goap::Fact& f : a.mEffects)
                {
                    arrival = arrival || f.mKey == Key::kPackArrival;
                }
                EXPECT_EQ(arrival, a.mSpend.mKey == Key::kMeat);
            }
        }
        EXPECT_GT(found, 0) << d.mActions.size();
        return spent;
    };
    EXPECT_EQ(spend(false, 2), 1);
    EXPECT_EQ(spend(false, 1), 0);
    EXPECT_EQ(spend(false, 0), 0);
    // (still up their webs, as before the first trip: not yet)
    EXPECT_EQ(spend(false, 2, false), 0);
    EXPECT_EQ(spend(true, 2), 0);
    // (a screen away from where it lets him out, 1100 on, up and about: it is on the floor all the same, frozen there, and wakes as he lands)
    EXPECT_EQ(spend(false, 2, true, 800), 1);
    // (the cost is the floor's, not the moment's: idle at the far end, walking, chasing and at their meal, every landing on it has them come, and
    // each costs a meat. The temple's second trip left them idle at the far end, and the way back in was planned for free: no meat, killed.)
    for (const s32 brain : {0, 2, 5})
    {
        EXPECT_EQ(spend(false, 2, true, 0, brain), 1) << brain;
        EXPECT_EQ(spend(false, 2, true, 800, brain), 1) << brain;
        EXPECT_EQ(spend(false, 1, true, 0, brain), 0) << brain;
    }
}

// AO save_all: let out by a bird portal on the floor of a pack up and about, the meat is thrown towards the pack, whichever way he goes on: they go for
// it before they reach him. A throw the other way that comes down 2 cells off did not leave this side unasked. Not with one Paramite, not with the pack
// on the other side of what a throw reaches. The temple's third trip: thrown left, 50 off, with the pack coming from the right.
TEST(BotGoTo, TheArrivalThrowIsTowardsThePackWhicheverWayHeGoesOn)
{
    const auto side = [](s32 paramites, s32 packX)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 2000, 313, 0));
        NavGraph g;
        g.Build(in);
        World world;
        for (s32 i = 0; i < paramites; i++)
        {
            ParamiteAt p = SeenParamite(packX + 25 * i, 0);
            p.mY = 313;
            world.mParamites.push_back(p);
        }
        const NavNode& here = g.Nodes()[NodeNear(g, 500, 313)];
        bool left = false;
        s32 kind = 0;
        const bool found = GoToTask::ArrivalTowardPack(g, world, here, left, kind);
        return found ? (left ? -1 : 1) : 0;
    };
    EXPECT_EQ(side(3, 1700), 1);
    EXPECT_EQ(side(3, 100), -1);
    EXPECT_EQ(side(1, 1700), 0);
    EXPECT_EQ(side(0, 1700), 0);
}

// AO save_all: a bird portal out onto the floor of a pack that is up and about carries a piece of meat to spend, and the arrival throw
// takes the Paramite of the corner with the rest: so crossing it does not ask for that Paramite's corner to be drawn off first. With one
// Paramite alone, or the corner of one that is not of the pack, it still does. The Paramonian Temple's path 2, the third trip: the
// crossing waited on "Paramite#14003 drawn off the corner" and had no plan.
TEST(BotParamite, ABirdPortalThatSpendsMeatOnAPackDoesNotAskForOneOfTheirCorners)
{
    const auto asks = [](s32 paramites, u32 cornerOf)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 800, 313, 0));
        in.mLines.push_back(Line(1100, 213, 2700, 213, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 600, 289, 624, 313);
        portal.mDir = 0;
        portal.mDestPath = -1;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 1200, 189, 1224, 213);
        out.mCamera = 1;
        in.mFeatures.push_back(out);
        NavFeature corner = Feature(FeatureKind::eDanger, 1150, 150, 1300, 220);
        corner.mA = 1;
        corner.mSwitch = World::ParamiteCornerSwitch(cornerOf, 0);
        in.mFeatures.push_back(corner);
        NavGraph g;
        g.Build(in);
        World world;
        for (s32 i = 0; i < paramites; i++)
        {
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9100 + i, 1500 + 25 * i, 189, 1524 + 25 * i, 213));
            ParamiteAt up = SeenParamite(1510 + 25 * i, 2);
            up.mId = 9100 + i;
            up.mY = 213;
            world.mParamites.push_back(up);
        }
        const s32 abe = g.NodeAt(312, 313, false, 30);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        s32 found = 0;
        s32 asked = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Cross portal", 0) == 0)
            {
                found++;
                for (const Goap::Fact& f : a.mPre)
                {
                    asked += f.mKey == Key::Switch(World::ParamiteCornerSwitch(cornerOf, 0)) ? 1 : 0;
                }
            }
        }
        EXPECT_GT(found, 0) << d.mActions.size();
        return asked;
    };
    EXPECT_EQ(asks(2, 9100), 0);
    EXPECT_EQ(asks(1, 9100), 1);
    EXPECT_EQ(asks(2, 9999), 1);
}

// AO save_all: the route's cost (Bot::EdgeCostFn) does not refuse a bird portal for the corner of a Paramite of the pack it lets him out on the floor of, as
// the plan's crossing does not ask for it: Domain::PackCornerLifts. Not with one Paramite, not for a walk, not in AE.
TEST(BotParamite, ThePortalsRouteCostDoesNotRefuseItForOneOfTheirCorners)
{
    const auto lifts = [](bool ae, s32 paramites, bool portalEdge)
    {
        NavInput in;
        in.mIsAe = ae;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 800, 313, 0));
        in.mLines.push_back(Line(1100, 213, 2700, 213, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 600, 289, 624, 313);
        portal.mDir = 0;
        portal.mDestPath = -1;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 1200, 189, 1224, 213);
        out.mCamera = 1;
        in.mFeatures.push_back(out);
        NavGraph g;
        g.Build(in);
        World world;
        for (s32 i = 0; i < paramites; i++)
        {
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9100 + i, 1500 + 25 * i, 189, 1524 + 25 * i, 213));
            ParamiteAt up = SeenParamite(1510 + 25 * i, 2);
            up.mId = 9100 + i;
            up.mY = 213;
            world.mParamites.push_back(up);
        }
        for (const NavEdge& e : g.Edges())
        {
            if ((e.mKind == EdgeKind::ePortal) == portalEdge && (portalEdge || e.mKind == EdgeKind::eWalk))
            {
                return Domain::PackCornerLifts(g, world, e, World::ParamiteCornerSwitch(9100, 0));
            }
        }
        ADD_FAILURE() << "no edge";
        return false;
    };
    EXPECT_TRUE(lifts(false, 2, true));
    EXPECT_FALSE(lifts(false, 1, true));
    EXPECT_FALSE(lifts(false, 2, false));
    EXPECT_FALSE(lifts(true, 2, true));
}

// AO save_all: what he does by a sack over a pack, as a function of what he sees. The wait is over when all the pack of the sack's floor is at the meat (brain 5)
// for more than 10 frames, or after a long while: not with one of them walking, not at once. The Paramonian Temple's path 2.
TEST(BotRescue, ThePackSackStepLeavesOnceAllOfThemAreAtTheMeat)
{
    NavNode to;
    to.mHalf = false;
    to.mY = 313;
    World world;
    const auto at = [&](s32 a, s32 b, s32 c)
    {
        world.mParamites.clear();
        for (const s32 brain : {a, b, c})
        {
            ParamiteAt p = SeenParamite(900, brain);
            p.mY = 313;
            world.mParamites.push_back(p);
        }
        return RescueTask::PackAfterTheMeat(world, to);
    };
    EXPECT_TRUE(at(5, 5, 5));
    EXPECT_FALSE(at(5, 5, 0));
    EXPECT_FALSE(at(2, 5, 5));
    // (one on its web up above, or on another floor, is not of the pack he waits for)
    world.mParamites.clear();
    ParamiteAt web = SeenParamite(900, 3);
    web.mY = 313;
    world.mParamites.push_back(web);
    ParamiteAt up = SeenParamite(900, 0);
    up.mY = 100;
    world.mParamites.push_back(up);
    EXPECT_TRUE(RescueTask::PackAfterTheMeat(world, to));
    EXPECT_TRUE(RescueTask::PackSackLeaves(true, 11));
    EXPECT_FALSE(RescueTask::PackSackLeaves(true, 10));
    EXPECT_FALSE(RescueTask::PackSackLeaves(false, 399));
}

// AO save_all: not out to the sack while the pack is at its meal (the sack's cell is by where they eat), for a while at most, and only for a sack over a pack in AO with
// no throwable in hand and not once the knock is begun.
TEST(BotRescue, HeWaitsForTheMealBeforeWalkingOutToTheSack)
{
    EXPECT_TRUE(RescueTask::SackMealWaits(false, 0, 0, 0, true));
    EXPECT_FALSE(RescueTask::SackMealWaits(false, 0, 0, 0, false));
    EXPECT_FALSE(RescueTask::SackMealWaits(true, 0, 0, 0, true));
    EXPECT_FALSE(RescueTask::SackMealWaits(false, 1, 0, 0, true));
    EXPECT_FALSE(RescueTask::SackMealWaits(false, 0, 1, 0, true));
    EXPECT_FALSE(RescueTask::SackMealWaits(false, 0, 0, 500, true));
}

// AO save_all: a Mudokon led by his x counts as stood on its portal's floor where it is, with a fed pack (it runs in by itself once the portal is open) or when it has
// not moved since the last look.
TEST(BotRescue, AFollowerOnItsPortalsFloorIsStoodWhenThePackWasFedOrItStopped)
{
    EXPECT_TRUE(RescueTask::MudokonStood(true, true, 7758, 7700));
    EXPECT_TRUE(RescueTask::MudokonStood(true, false, 7758, 7758));
    EXPECT_FALSE(RescueTask::MudokonStood(true, false, 7758, 7700));
    EXPECT_FALSE(RescueTask::MudokonStood(false, true, 7758, 7758));
}

// AO save_all: the rescue by the sack, begun inside right after a feed, needs a landing first: only for a knock told from where the sack is knocked, with a pack up near
// him; and the landing counts as made from the start only when what they were fed is over (World::mPackBusy).
TEST(BotParamite, ARescueBySackRightAfterAFeedBeginsWithALanding)
{
    EXPECT_TRUE(Domain::NeedsLanding(true, true, true, true));
    EXPECT_FALSE(Domain::NeedsLanding(false, true, true, true));
    EXPECT_FALSE(Domain::NeedsLanding(true, false, true, true));
    EXPECT_FALSE(Domain::NeedsLanding(true, true, false, true));
    EXPECT_FALSE(Domain::NeedsLanding(true, true, true, false));
    EXPECT_EQ(Domain::PackArrivalStart(true), 0);
    EXPECT_EQ(Domain::PackArrivalStart(false), 1);
}

// AO save_all: the arrival's throw is waited out for the pack to be at the meat (some frames, or a long while), and not at all while none of them is on his screen yet
// and the pack is up and about off it: they see the meat as they come.
TEST(BotGoTo, TheArrivalsWaitIsOverWhenThePackIsAtTheMeatOrNotYetOnHisScreen)
{
    EXPECT_TRUE(GoToTask::ArrivalDone(11, 3, true, false));
    EXPECT_FALSE(GoToTask::ArrivalDone(10, 3, true, false));
    EXPECT_FALSE(GoToTask::ArrivalDone(30, 3, false, false));
    EXPECT_TRUE(GoToTask::ArrivalDone(61, 3, false, false));
    EXPECT_TRUE(GoToTask::ArrivalDone(1, 0, false, true));
    EXPECT_FALSE(GoToTask::ArrivalDone(1, 0, false, false));
}

// AO save_all: run off the fall at the end of a ledge when the way goes on past it and a pack is on the floor below, not when a wall is by the landing (a knockback, a get-up with
// the pack below). The Paramonian Temple's path 2, off the ledge of 8732.
TEST(BotGoTo, TheRunOffAFallIsNotMadeWithAWallByTheLanding)
{
    EXPECT_TRUE(GoToTask::RunsOffTheFall(true, false, true));
    EXPECT_FALSE(GoToTask::RunsOffTheFall(true, true, true));
    EXPECT_FALSE(GoToTask::RunsOffTheFall(false, false, true));
    EXPECT_FALSE(GoToTask::RunsOffTheFall(true, false, false));
}

// AO save_all: let out by a bird portal on the floor of a pack up and about, a few cells from where the map has the exit, is out of the portal's step: the next step is from
// where he landed. Not for a walk, not with one Paramite, not on another floor, not in AE.
TEST(BotGoTo, LandedOutOfAPortalOnAPacksFloorTheStepIsDone)
{
    const auto done = [](EdgeKind kind, s32 paramites, bool ae, bool otherFloor)
    {
        NavInput in;
        in.mIsAe = ae;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        in.mLines.push_back(Line(0, 213, 900, 213, 0));
        NavGraph g;
        g.Build(in);
        World world;
        for (s32 i = 0; i < paramites; i++)
        {
            ParamiteAt p = SeenParamite(700 + 25 * i, 0);
            p.mY = 313;
            world.mParamites.push_back(p);
        }
        const s32 cur = NodeNear(g, 500, 313);
        const s32 built = otherFloor ? NodeNear(g, 300, 213) : NodeNear(g, 300, 313);
        return GoToTask::DoneOnLanding(g, world, kind, cur, built, ae, true);
    };
    EXPECT_TRUE(done(EdgeKind::ePortal, 2, false, false));
    EXPECT_FALSE(done(EdgeKind::eWalk, 2, false, false));
    EXPECT_FALSE(done(EdgeKind::ePortal, 1, false, false));
    EXPECT_FALSE(done(EdgeKind::ePortal, 2, false, true));
    EXPECT_FALSE(done(EdgeKind::ePortal, 2, true, false));
}

// AO save_all: with a pack up and about on his floor a way that a sleeper's ears would have him sneak is run, not sneaked: no stopping to walk. A sleeper alone is sneaked
// past still. The Paramonian Temple's path 2: the pack's meal is 220 frames.
TEST(BotGoTo, WithAPackUpAndAboutOnHisFloorASleepersEarsDoNotHaveHimSneak)
{
    const auto gait = [](s32 paramites)
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        NavGraph probe;
        probe.Build(in);
        BotTestAccess::Set(bot, in, true, probe.Nodes()[NodeNear(probe, 700, 313)].mX, 313);
        RockAt sleeper;
        sleeper.mX = 450;
        sleeper.mY = 313;
        BotTestAccess::TheWorld(bot).mFleechesAsleep.push_back(sleeper);
        for (s32 i = 0; i < paramites; i++)
        {
            ParamiteAt p = SeenParamite(1200 + 25 * i, 0);
            p.mY = 313;
            BotTestAccess::TheWorld(bot).mParamites.push_back(p);
        }
        const NavGraph& nav = bot.Nav();
        const s32 to = NodeNear(nav, 300, 313);
        GoToTask task("along the floor", [to](s32 n)
                      { return n == to; });
        const TaskStep step = task.Next(bot, "");
        EXPECT_EQ(step.mKind, TaskStep::Kind::ePrim);
        return step.mPrim.mGait;
    };
    EXPECT_EQ(gait(0), Gait::eSneak);
    EXPECT_NE(gait(2), Gait::eSneak);
    EXPECT_EQ(gait(1), Gait::eSneak);
}

// AO save_all: a meat sack that hangs over a ledge above the floor a pack of Paramites is up and about on (two or more of the map's, one of
// them down below the ledge, within their brains' reach) can be knocked down for them from the cell under it, when he is within two screens
// of it. Not with one Paramite, or none, nor for the while the pack is at the meat that fell from it already (World::mPackBusy). The
// Paramonian Temple's path 2, Secret A: the second and third trips, the sack 15002 over the ledge of 8732.
TEST(BotParamite, AMeatSackOverAPacksFloorIsKnockedDownFromItsLedge)
{
    const auto knockWith = [](s32 paramites, bool busy, bool sackIsMeat, bool planning)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        in.mLines.push_back(Line(300, 213, 600, 213, 0));
        NavGraph g;
        g.Build(in);
        World world;
        Entity sack = MakeEntity(EntityKind::eRockSack, 9200, 415, 180, 439, 213);
        sack.mInputs[1] = sackIsMeat ? 1 : 0;
        world.mEntities.push_back(sack);
        for (s32 i = 0; i < paramites; i++)
        {
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9100 + i, 540 + 25 * i, 289, 564 + 25 * i, 313));
        }
        world.mPackBusy = busy;
        const s32 abe = NodeNear(g, 262, 313);
        s32 under = -1;
        const Entity* found = Domain::KnockSack(g, world, &under, abe, nullptr, planning);
        EXPECT_EQ(found != nullptr, under >= 0);
        return found != nullptr;
    };
    const auto knock = [&knockWith](s32 paramites, bool busy, bool sackIsMeat = true)
    {
        return knockWith(paramites, busy, sackIsMeat, false);
    };
    const auto knockPlanned = [&knockWith](s32 paramites, bool busy)
    {
        return knockWith(paramites, busy, true, true);
    };
    EXPECT_TRUE(knock(2, false));
    EXPECT_TRUE(knock(3, false));
    EXPECT_FALSE(knock(1, false));
    EXPECT_FALSE(knock(0, false));
    EXPECT_FALSE(knock(2, true));
    // (a pass that plans a rescue for later does not count the pack as busy)
    EXPECT_TRUE(knockPlanned(2, true));
    EXPECT_FALSE(knock(2, false, false));
}

// AO save_all: the sack over the pack is knocked down once the pack's meal is over: with one of them at meat (brain 5) on that floor, a
// piece of meat that falls is not seen (they go back to their beat when it is eaten), so KnockSack says there is a meal, and he waits
// under the sack for it. Not for one at the very sack: that meat has fallen already. The Paramonian Temple's path 2, the second trip: the
// meat thrown as he came in was being eaten at 7755 when the sack's was knocked down, and the second meal was never seen.
TEST(BotParamite, TheSackOverAPackIsKnockedOnceTheirMealIsOver)
{
    const auto meal = [](s32 brain, s32 x, bool planning = false)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        in.mLines.push_back(Line(300, 213, 600, 213, 0));
        NavGraph g;
        g.Build(in);
        World world;
        Entity sack = MakeEntity(EntityKind::eRockSack, 9200, 415, 180, 439, 213);
        sack.mInputs[1] = 1;
        world.mEntities.push_back(sack);
        for (s32 i = 0; i < 2; i++)
        {
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9100 + i, 540 + 25 * i, 289, 564 + 25 * i, 313));
            ParamiteAt p = SeenParamite(x + 25 * i, brain);
            p.mY = 313;
            world.mParamites.push_back(p);
        }
        const s32 abe = NodeNear(g, 262, 313);
        s32 under = -1;
        bool atMeal = false;
        const Entity* found = Domain::KnockSack(g, world, &under, abe, &atMeal, planning);
        return std::make_pair(found != nullptr, atMeal);
    };
    EXPECT_EQ(meal(5, 900), std::make_pair(true, true));
    EXPECT_EQ(meal(0, 900), std::make_pair(true, false));
    EXPECT_EQ(meal(2, 900), std::make_pair(true, false));
    // (the meat that fell from it already, they are at it: not again)
    EXPECT_EQ(meal(5, 430), std::make_pair(false, false));
    // (but a rescue planned for later counts on the sack: they are done with that meat long before the trip)
    EXPECT_TRUE(meal(5, 430, true).first);
}

// AO save_all: a meat sack over a floor a pack of Paramites is up and about on (the three at the meat by it, after a rescue that fed
// them) is not got meat from: it is among them. With the pack still to be woken, or none, it is. Paramonian Temple path 2, Secret A.
TEST(BotParamite, ASackAmongAPackThatIsUpIsNotGotMeatFrom)
{
    const auto offered = [](bool packUp, bool paramites, bool among = true)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        in.mLines.push_back(Line(2800, 313, 3500, 313, 0));
        NavGraph g;
        g.Build(in);
        World world;
        Entity sack = MakeEntity(EntityKind::eRockSack, 9200, 415, 280, 439, 313);
        sack.mInputs[1] = 1;
        world.mEntities.push_back(sack);
        for (s32 i = 0; paramites && i < 3; i++)
        {
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9100 + i, 540 + 25 * i, 289, 564 + 25 * i, 313));
            if (packUp)
            {
                ParamiteAt up = SeenParamite(550 + 25 * i, 5);
                up.mY = 313;
                world.mParamites.push_back(up);
            }
        }
        const s32 abe = among ? NodeNear(g, 262, 313) : NodeNear(g, 3062, 313);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Get meat from", 0) == 0)
            {
                return true;
            }
        }
        return false;
    };
    EXPECT_FALSE(offered(true, true));
    EXPECT_TRUE(offered(false, true));
    EXPECT_TRUE(offered(false, false));
    // (the pack up, but he is on another screen: planned, the pack is where it was left)
    EXPECT_TRUE(offered(true, true, false));
}

// AO, saving them: a Mudokon on a ledge he has no near way up onto (AoFarOnto) is told from a cell of its screen off its ledge
// (RescueTask::AoFarTellCells), as one he has no way onto at all is. The Stock Yards' path 2: #9006, sent off the ledge of 315
// ahead of #10007, stands at 4636,675, and the way onto that floor from the 796 floor under it is back past the Slig of 800.
TEST(BotAoSaves, AMudokonOnAFloorWithOnlyAFarWayOntoItIsToldFromBelow)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(350, 200, 523, 200, 0));
    in.mLines.push_back(Line(250, 350, 760, 350, 0));
    // (a floor over its ledge: it can't come up to him there)
    in.mLines.push_back(Line(300, 60, 600, 60, 0));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(450, 200, false, 10);
    const s32 above = g.NodeAt(450, 60, false, 10);
    const s32 ledge = g.NodeAt(400, 200, false, 10);
    const s32 below = g.NodeAt(450, 350, false, 10);
    ASSERT_GE(mud, 0);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(below, 0);
    EXPECT_TRUE(Domain::AoFarOnto(g, below, mud));
    EXPECT_FALSE(Domain::AoFarOnto(g, ledge, mud));
    const std::set<s32> cells = RescueTask::AoFarTellCells(g, mud, false);
    EXPECT_EQ(cells.count(below), 1u);
    EXPECT_EQ(cells.count(ledge), 0u);
    if (above >= 0)
    {
        EXPECT_EQ(cells.count(above), 0u);
    }
    for (const s32 c : cells)
    {
        EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(c)].mY, 350);
        EXPECT_LE(std::abs(g.Nodes()[static_cast<std::size_t>(c)].mX - g.Nodes()[static_cast<std::size_t>(mud)].mX), 150);
    }
}

// AO, saving them: the cells a Mudokon on a far ledge is told from are on the side of it that its way to the portal leaves by, at
// least a cell off its x, when others are left (portalX). The Stock Yards' path 2: #9006 told from the east of 4636, not toward
// Mine#8005 on the west.
TEST(BotAoSaves, TheTellCellsAreOnThePortalsSideOfTheMudokon)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(350, 200, 523, 200, 0));
    in.mLines.push_back(Line(250, 350, 760, 350, 0));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(450, 200, false, 10);
    ASSERT_GE(mud, 0);
    const std::set<s32> all = RescueTask::AoFarTellCells(g, mud, false);
    const std::set<s32> east = RescueTask::AoFarTellCells(g, mud, false, 700);
    const std::set<s32> west = RescueTask::AoFarTellCells(g, mud, false, 300);
    ASSERT_FALSE(east.empty());
    ASSERT_FALSE(west.empty());
    EXPECT_LT(east.size(), all.size());
    for (const s32 c : east)
    {
        EXPECT_GE(g.Nodes()[static_cast<std::size_t>(c)].mX - g.Nodes()[static_cast<std::size_t>(mud)].mX, 24);
    }
    for (const s32 c : west)
    {
        EXPECT_GE(g.Nodes()[static_cast<std::size_t>(mud)].mX - g.Nodes()[static_cast<std::size_t>(c)].mX, 24);
    }
}

// AO, saving them: the Mudokon sent off is swapped for another left on the floor, and what the task knew of the first being behind
// him or told from below goes with it (RescueTask::SwapMud). The Stock Yards' path 2: after the swap to #10007 the task stood 670 frames
// "waiting for it to come on", as if #10007 were behind him off the screen.
TEST(BotAoSaves, TheSwapToAnotherMudokonClearsTheFollowerState)
{
    RescueTask task(9006, 7001);
    task.SetFollowerStateForTest(true, 300, true);
    EXPECT_FALSE(task.FollowerStateClear());
    task.SwapMud(10007);
    EXPECT_TRUE(task.FollowerStateClear());
}

// AO, saving them: a Mudokon he has only a far way onto is told from below as soon as there are cells to tell it from, also when he
// already stands on one (RescueTask::NoteFarTell): the remote hello is then the first step, not a walk to the Mudokon's floor.
TEST(BotAoSaves, AFarTellSetMakesTheHelloRemoteEvenFromACellOfIt)
{
    RescueTask task(9006, 7001);
    EXPECT_FALSE(task.UnderFar());
    task.NoteFarTell({});
    EXPECT_FALSE(task.UnderFar());
    task.NoteFarTell({5});
    EXPECT_TRUE(task.UnderFar());
}

// AO, saving them: a cell is not one to tell from when a live mine of that floor lies between it and the Mudokon's x, if there are
// others (AoFarTellCells' world argument). The Stock Yards' path 2: Mine#8005 at 4562 west of #9006 at 4636 on the floor under it.
TEST(BotAoSaves, ATellCellPastALiveMineIsNotOneWhenOthersAreLeft)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(350, 200, 523, 200, 0));
    in.mLines.push_back(Line(250, 350, 760, 350, 0));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(450, 200, false, 10);
    ASSERT_GE(mud, 0);
    World world;
    // (a mine on the lower floor west of the Mudokon)
    world.mEntities.push_back(MakeEntity(EntityKind::eMine, 8005, 352, 345, 376, 350));
    const std::set<s32> none = RescueTask::AoFarTellCells(g, mud, false, RescueTask::kNoX, nullptr);
    const std::set<s32> with = RescueTask::AoFarTellCells(g, mud, false, RescueTask::kNoX, &world);
    ASSERT_FALSE(with.empty());
    EXPECT_LT(with.size(), none.size());
    for (const s32 c : with)
    {
        EXPECT_GT(g.Nodes()[static_cast<std::size_t>(c)].mX, 364);
    }
}

// AO, the Stock Yards' path 4 (Secret F): the Slog asleep on the floor whose zone wakes it, the ledge 100 over the floor a running jump
// up. The run through the zone to a refuge there, with no Slig to take over (Domain's ZoneSlogRunIns): built when the ledge is 90 or more over the floor (out of the Slog's reach) and the lead is there (kPullUpLead), not when the ledge is lower.
static Domain RefugeRunDomain(s32 slogX, s32 ledgeY, s32* actionIndex, NavGraph& g, bool idleSlogOnFloor = false, s32 abeX = 300, bool zoneWalked = false, s32 zoneEnd = 380)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(250, 313, 600, 313, 0));
    in.mLines.push_back(Line(480, ledgeY, 560, ledgeY, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 480, ledgeY + 3, 504, 322);
    hoist.mDir = 0;
    in.mFeatures.push_back(hoist);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 330, 290, zoneEnd, 330);
    zone.mSwitch = 225;
    zone.mA = 0;
    in.mFeatures.push_back(zone);
    g.Build(in);
    World world;
    Entity slog = MakeEntity(EntityKind::eSlog, 9002, slogX - 12, 295, slogX + 12, 315);
    slog.mInputs[5] = 225;
    world.mAoSlogsAsleep.push_back(slog);
    if (idleSlogOnFloor)
    {
        // (another Slog, awake and not after him yet, on the floor: a drop onto it is a crossing of its own)
        SlogAt idle;
        idle.mX = 580;
        idle.mY = 313;
        world.mSlogs.push_back(idle);
    }
    if (zoneWalked)
    {
        world.mSwitches[225] = 1;
    }
    Domain d = Domain::Build(g, world, g.NodeAt(abeX, 313, false), nullptr, false, true);
    *actionIndex = -1;
    for (std::size_t i = 0; i < d.mActions.size(); i++)
    {
        if (d.mActions[i].mName.find("Run from Slog#9002") != std::string::npos)
        {
            *actionIndex = static_cast<s32>(i);
        }
    }
    return d;
}

TEST(BotAoSaves, ARunFromAZoneSlogUpToARefugeIsBuiltWithNoSligWhenTheLeadIsThere)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = RefugeRunDomain(270, 214, &a, g);
    ASSERT_GE(a, 0) << d.Text();
    const Goap::Action& run = d.mActions[static_cast<std::size_t>(a)];
    const DomainStep& step = d.mSteps[static_cast<std::size_t>(run.mTag)];
    EXPECT_EQ(step.mKind, StepKind::eZone);
    EXPECT_GT(step.mRunIn, 0);
    // (no take-over after it)
    EXPECT_EQ(step.mTarget, 0u);
    EXPECT_EQ(step.mRunSlog, 9002u);
    EXPECT_TRUE(HasFact(run.mEffects, Key::Switch(225), 1));
    EXPECT_TRUE(HasFact(run.mPre, Key::Switch(225), 0));
}

TEST(BotAoSaves, ARunFromAZoneSlogUpToARefugeIsNotBuiltWhenTheLedgeIsNotNinetyOverTheFloor)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = RefugeRunDomain(270, 240, &a, g);
    EXPECT_LT(a, 0) << d.Text();
}

// And with it loose, a crossing onto its floor wants its zone not walked into yet (the zone-switch-0 pre): the drop from the refuge
// onto the floor the Slog runs is shut once the run is made.
TEST(BotAoSaves, ACrossingOntoAZoneSlogsFloorWantsItsZoneNotYetWalkedInto)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = RefugeRunDomain(270, 214, &a, g, true);
    ASSERT_GE(a, 0) << d.Text();
    s32 drops = 0;
    for (const Goap::Action& action : d.mActions)
    {
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(action.mTag)];
        if (st.mKind != StepKind::eCross || st.mEdge < 0)
        {
            continue;
        }
        const NavEdge& e = g.Edges()[static_cast<std::size_t>(st.mEdge)];
        if (e.mKind != EdgeKind::eWalk && g.Nodes()[e.mFrom].mY == 214 && g.Nodes()[e.mTo].mY == 313)
        {
            drops++;
            EXPECT_TRUE(HasFact(action.mPre, Key::Switch(225), 0)) << action.mName;
        }
    }
    EXPECT_GT(drops, 0);
}

// What the Slog's floor is: the cells reached by walks from where it lies, and not the ledge over it (Domain::AoWalkedFrom, AoZoneSlogFloor).
TEST(BotAoSaves, ASlogsFloorIsWhatItWalksToAndNotALedgeOverIt)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = RefugeRunDomain(270, 214, &a, g);
    const s32 slogNode = g.NodeAt(270, 313, false, 30);
    ASSERT_GE(slogNode, 0);
    const std::vector<bool> floor = Domain::AoWalkedFrom(g, slogNode);
    EXPECT_TRUE(floor[static_cast<std::size_t>(g.NodeAt(420, 313, false, 10))]);
    EXPECT_FALSE(floor[static_cast<std::size_t>(g.NodeAt(520, 214, false, 10))]);
    World world;
    Entity slog = MakeEntity(EntityKind::eSlog, 9002, 258, 295, 282, 315);
    slog.mInputs[5] = 225;
    world.mAoSlogsAsleep.push_back(slog);
    EXPECT_EQ(Domain::AoZoneSlogFloor(g, world, g.NodeAt(420, 313, false, 10)), 225);
    EXPECT_EQ(Domain::AoZoneSlogFloor(g, world, g.NodeAt(520, 214, false, 10)), 0);
}

// AO, saving them: a drop onto the floor of a Slog that is after him, parked under his ledge, is no way of the ledge's region: from
// the ledge the floor is not "reached" by hopping down (Domain's OntoChasingAoSlogFloor). With the Slog asleep it is the same region.
TEST(BotAoSaves, ADropOntoTheFloorOfAChasingSlogUnderHisLedgeIsNotOfHisRegion)
{
    const auto regions = [](bool chasing, bool* split, bool portal = true) -> void
    {
        NavInput in = AoInput();
        in.mSaves = true;
        in.mLines.push_back(Line(250, 313, 600, 313, 0));
        in.mLines.push_back(Line(480, 214, 560, 214, 0));
        // (a bird portal on the Slog's floor: the dash is the other way)
        if (portal)
        {
            in.mFeatures.push_back(Feature(FeatureKind::ePortal, 270, 285, 294, 313));
        }
        // (the ledge and the floor are one region: a hoist up and a drop down)
        NavFeature hoist = Feature(FeatureKind::eHoist, 480, 217, 504, 322);
        hoist.mDir = 0;
        in.mFeatures.push_back(hoist);
        NavGraph g;
        g.Build(in);
        World world;
        SlogAt slog;
        slog.mX = 520;
        slog.mY = 313;
        slog.mChasing = chasing;
        // (asleep: no Slog after him, no split)
        slog.mAsleep = !chasing;
        world.mSlogs.push_back(slog);
        const Domain d = Domain::Build(g, world, g.NodeAt(520, 214, false, 10), nullptr, false, true);
        const s32 ledge = g.NodeAt(520, 214, false, 10);
        const s32 floor = g.NodeAt(420, 313, false, 10);
        *split = d.mRegions[static_cast<std::size_t>(ledge)] != d.mRegions[static_cast<std::size_t>(floor)];
    };
    bool chasing = false;
    bool idle = false;
    bool noDash = true;
    regions(true, &chasing);
    regions(false, &idle);
    regions(true, &noDash, false);
    EXPECT_TRUE(chasing);
    EXPECT_FALSE(idle);
    // (with no portal on the Slog's floor there is no dash: the drop is the region's, as it was. The return's path 8, its sack)
    EXPECT_FALSE(noDash);
}

// AO, saving them: that drop is a crossing of its own that is dear, not shut: it needs no "Slog loose" fact (Key::kSlogLoose = 0) and costs
// Domain::kChasedSlogDropCost more than the same drop with the Slog asleep. The Stock Yards' return path 3 and 4 (no other way off the ledge).
TEST(BotAoSaves, ADropOntoTheFloorOfAChasingSlogIsDearNotShut)
{
    const auto drop = [](bool chasing, bool* needsNoLoose, s32* cost)
    {
        NavInput in = AoInput();
        in.mSaves = true;
        in.mLines.push_back(Line(250, 313, 600, 313, 0));
        in.mLines.push_back(Line(480, 214, 560, 214, 0));
        in.mFeatures.push_back(Feature(FeatureKind::ePortal, 270, 285, 294, 313));
        NavGraph g;
        g.Build(in);
        World world;
        SlogAt slog;
        slog.mX = 520;
        slog.mY = 313;
        slog.mChasing = chasing;
        slog.mAsleep = !chasing;
        world.mSlogs.push_back(slog);
        const Domain d = Domain::Build(g, world, g.NodeAt(520, 214, false, 10), nullptr, false, true);
        *cost = -1;
        *needsNoLoose = true;
        for (const Goap::Action& a : d.mActions)
        {
            const DomainStep& st = d.mSteps[a.mTag];
            if (st.mKind != StepKind::eCross || st.mEdge < 0 || g.Nodes()[static_cast<std::size_t>(g.Edges()[static_cast<std::size_t>(st.mEdge)].mFrom)].mY != 214 || g.Nodes()[static_cast<std::size_t>(g.Edges()[static_cast<std::size_t>(st.mEdge)].mTo)].mY != 313)
            {
                continue;
            }
            if (*cost < 0 || a.mCost < *cost)
            {
                *cost = a.mCost;
                *needsNoLoose = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kSlogLoose, 0}) != a.mPre.end();
            }
        }
    };
    bool chasingNeeds = true;
    bool idleNeeds = true;
    s32 chasingCost = -1;
    s32 idleCost = -1;
    drop(true, &chasingNeeds, &chasingCost);
    drop(false, &idleNeeds, &idleCost);
    ASSERT_GE(chasingCost, 0);
    ASSERT_GE(idleCost, 0);
    EXPECT_FALSE(chasingNeeds);
    const s32 price = Domain::kChasedSlogDropCost;
    EXPECT_GE(chasingCost - idleCost, price);
}

// AO, saving them: the cell a bird portal on a Slog's floor is chanted open from for the dash into it (Domain::DashChantCell): on the portal's
// screen, off the floor, 90 or more over the landing, and in the perch's own region the one farthest from the landing, where the Slog then
// parks under him, behind the dash (the Stock Yards' path 4: 2463 over the lip of 2413, not the lip). Else the one nearest the portal.
TEST(BotAoSaves, TheChantCellOfADashIsTheFarthestOfThePerchFromTheLanding)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(250, 313, 600, 313, 0));
    in.mLines.push_back(Line(480, 213, 560, 213, 0));
    // (a second ledge on the same screen, over the floor too, but not joined to the first)
    in.mLines.push_back(Line(250, 213, 330, 213, 0));
    NavGraph g;
    g.Build(in);
    std::vector<s32> regions(g.Nodes().size(), 0);
    std::vector<bool> reached(g.Nodes().size(), true);
    const s32 lip = g.NodeAt(490, 213, false, 10);
    const s32 land = g.NodeAt(390, 313, false, 10);
    ASSERT_GE(lip, 0);
    ASSERT_GE(land, 0);
    // (the first ledge one region, the second another, the floor a third)
    for (std::size_t n = 0; n < regions.size(); n++)
    {
        regions[n] = g.Nodes()[n].mY == 313 ? 2 : (g.Nodes()[n].mX >= 480 ? 0 : 1);
    }
    const auto onFloor = [&g](s32 n) { return g.Nodes()[static_cast<std::size_t>(n)].mY == 313; };
    const s32 cam = g.CameraOf(500, 213 - 5);
    const s32 chant = Domain::DashChantCell(g, regions, reached, onFloor, lip, land, 300, cam, 1);
    ASSERT_GE(chant, 0);
    // (in the perch's own region, the end farthest from the landing at 390: the east end, not the lip)
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(chant)].mY, 213);
    EXPECT_GE(g.Nodes()[static_cast<std::size_t>(chant)].mX, 540);
    // (the perch's cells not reached: the nearest the portal at 300, on the other ledge)
    std::vector<s32> apart = regions;
    for (std::size_t n = 0; n < apart.size(); n++)
    {
        apart[n] = g.Nodes()[n].mY == 313 ? 2 : (g.Nodes()[n].mX >= 480 ? 3 : 1);
    }
    std::vector<bool> notPerch = reached;
    for (std::size_t n = 0; n < notPerch.size(); n++)
    {
        notPerch[n] = !(g.Nodes()[n].mY == 213 && g.Nodes()[n].mX >= 480);
    }
    const s32 other = Domain::DashChantCell(g, apart, notPerch, onFloor, lip, land, 300, cam, 1);
    ASSERT_GE(other, 0);
    EXPECT_LE(g.Nodes()[static_cast<std::size_t>(other)].mX, 330);
}

TEST(BotAoSaves, TheChantCellOfADashIsNotOneOnTheFloorOrLessThanNinetyOverTheLanding)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(250, 313, 600, 313, 0));
    // (a ledge 60 over the floor: no chant cell)
    in.mLines.push_back(Line(480, 253, 560, 253, 0));
    NavGraph g;
    g.Build(in);
    const std::vector<s32> regions(g.Nodes().size(), 0);
    const std::vector<bool> reached(g.Nodes().size(), true);
    const s32 lip = g.NodeAt(490, 253, false, 10);
    const s32 land = g.NodeAt(390, 313, false, 10);
    ASSERT_GE(lip, 0);
    const auto onFloor = [&g](s32 n) { return g.Nodes()[static_cast<std::size_t>(n)].mY == 313; };
    EXPECT_LT(Domain::DashChantCell(g, regions, reached, onFloor, lip, land, 300, g.CameraOf(500, 248), 1), 0);
    // (nor one not reached)
    NavInput in2 = AoInput();
    in2.mLines.push_back(Line(250, 313, 600, 313, 0));
    in2.mLines.push_back(Line(480, 213, 560, 213, 0));
    NavGraph g2;
    g2.Build(in2);
    const std::vector<bool> none(g2.Nodes().size(), false);
    const auto floor2 = [&g2](s32 n) { return g2.Nodes()[static_cast<std::size_t>(n)].mY == 313; };
    EXPECT_LT(Domain::DashChantCell(g2, std::vector<s32>(g2.Nodes().size(), 0), none, floor2, g2.NodeAt(490, 213, false, 10), g2.NodeAt(390, 313, false, 10), 300, g2.CameraOf(500, 208), 1), 0);
}

// AO, saving them: the Slogs asleep on a cell's screen within 640 of it and 250 of its height, of its scale (Domain::AoSleepersNear).
TEST(BotAoSaves, SleepersNearAreThoseOnTheScreenWithin640AndOfTheScale)
{
    World world;
    Entity near = MakeEntity(EntityKind::eSlog, 12002, 3639, 1150, 3663, 1173);
    world.mAoSlogsAsleep.push_back(near);
    // (far: 700 off; another screen; half scale; a floor 400 over)
    world.mAoSlogsAsleep.push_back(MakeEntity(EntityKind::eSlog, 1, 3000, 1250, 3024, 1275));
    world.mAoSlogsAsleep.push_back(MakeEntity(EntityKind::eSlog, 2, 2400, 1250, 2424, 1275));
    Entity half = MakeEntity(EntityKind::eSlog, 3, 3639, 1150, 3663, 1173);
    half.mHalf = true;
    world.mAoSlogsAsleep.push_back(half);
    world.mAoSlogsAsleep.push_back(MakeEntity(EntityKind::eSlog, 4, 3639, 800, 3663, 823));
    const std::vector<u32> got = Domain::AoSleepersNear(world, 3512, 1276, false, 1024);
    EXPECT_EQ(got, (std::vector<u32>{12002u}));
}

// AO, saving them: a bird portal's dash (Domain::DashSlogBehind): made with the Slog behind him (the landing between it and the portal) or
// the portal between him and it; not with it between him and the portal.
TEST(BotAoSaves, ADashIsMadeOnlyWithTheSlogBehindOrTheBirdPortalBeforeIt)
{
    // (right ledge of the Stock Yards' Secret E: landing 3537, portal at 2638, the Slog parked at 3624: behind)
    EXPECT_TRUE(Domain::DashSlogBehind(3537, 2638, 3624));
    // (left ledge: landing 3487, the Slog at 3347 between it and the portal: no)
    EXPECT_FALSE(Domain::DashSlogBehind(3487, 2638, 3347));
    // (path 4's top: landing 5535, the portal at 5436, the Slog at 5403 beyond the portal: yes)
    EXPECT_TRUE(Domain::DashSlogBehind(5535, 5436, 5403));
}

// AO, saving them: with a Slog asleep on a Mudokon's screen, the word to it is not the plain rescue (its hello wakes the Slog, which comes for
// him on the floor): that one waits for the Slog dead, and the rescue is by a chant from a refuge over the floor, not on its edge and the farthest
// from the Mudokon. The Stock Yards' path 4, Secret E: #12001 at 3512,1276 and Slog#12002 asleep on the ledge of 3651,1173.
TEST(BotAoSaves, ARescueWithASlogAsleepOnItsScreenIsByAChantFromARefugeFarFromIt)
{
    const auto build = [](bool sleeper, bool* plainNeedsDead, s32* chantX, s32* chantY)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 300, 600, 300, 0));
        in.mLines.push_back(Line(300, 200, 420, 200, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 400, 203, 424, 297);
        hoist.mDir = 0;
        in.mFeatures.push_back(hoist);
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 538, 280, 562, 300));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 580, 280, 604, 300);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        if (sleeper)
        {
            world.mAoSlogsAsleep.push_back(MakeEntity(EntityKind::eSlog, 12002, 480, 177, 504, 200));
        }
        const Domain d = Domain::Build(g, world, g.NodeAt(340, 200, false), nullptr, false, true);
        *plainNeedsDead = false;
        *chantX = -1;
        *chantY = -1;
        bool plain = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#1007") != 0)
            {
                continue;
            }
            if (a.mName.find(" by a chant from ") != std::string::npos)
            {
                const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
                *chantX = g.Nodes()[static_cast<std::size_t>(st.mEdge)].mX;
                *chantY = g.Nodes()[static_cast<std::size_t>(st.mEdge)].mY;
            }
            else
            {
                plain = true;
                *plainNeedsDead = HasFact(a.mPre, Key::Switch(World::HazardSwitch(12002)), 1);
            }
        }
        return plain;
    };
    bool dead = false;
    s32 x = -1;
    s32 y = -1;
    EXPECT_TRUE(build(true, &dead, &x, &y));
    EXPECT_TRUE(dead);
    EXPECT_EQ(y, 200);
    // (the refuge farthest from the Mudokon: the west end of the ledge)
    EXPECT_LE(x, 325);
    bool deadNone = true;
    EXPECT_TRUE(build(false, &deadNone, &x, &y));
    EXPECT_FALSE(deadNone);
    // (no Slog asleep: the plain rescue needs no dead Slog. The Mudokon is on its portal's floor and runs to it alone, so the chant alone (temple 1's rule,
    // aoAlone) is also offered, from the ledge he stands on: no longer "no chant action" as before it)
}

// AO, the Stock Yards' path 4: in by a portal onto the zone's floor he is in the zone already: the run is made from the cell he stands on, not
// from back where the zone begins (a walk toward the Slog). Domain's ZoneSlogRunIns, `from = mAbeNode`.
TEST(BotAoSaves, ARefugeRunThroughAZoneHeStandsInIsMadeFromWhereHeStands)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = RefugeRunDomain(270, 214, &a, g, false, 370, false, 440);
    ASSERT_GE(a, 0) << d.Text();
    const DomainStep& step = d.mSteps[static_cast<std::size_t>(d.mActions[static_cast<std::size_t>(a)].mTag)];
    EXPECT_EQ(step.mRunFrom - 1, g.NodeAt(370, 313, false));
    // (not in the zone: from the cell of the floor beside it, as before)
    s32 b = -1;
    NavGraph g2;
    const Domain d2 = RefugeRunDomain(270, 214, &b, g2, false, 300, false, 440);
    ASSERT_GE(b, 0) << d2.Text();
    const DomainStep& step2 = d2.mSteps[static_cast<std::size_t>(d2.mActions[static_cast<std::size_t>(b)].mTag)];
    EXPECT_NE(step2.mRunFrom - 1, g2.NodeAt(300, 313, false));
}

// AO, the Stock Yards' path 4: the zone already walked into (the switch on) with the Slog not up yet: the run to the refuge is still built, with no
// "zone not walked" pre (ZoneSlogRunIns' zoneWalked).
TEST(BotAoSaves, ARefugeRunIsStillBuiltWithTheZoneWalkedIntoAndTheSlogNotUp)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = RefugeRunDomain(270, 214, &a, g, false, 370, true, 440);
    ASSERT_GE(a, 0) << d.Text();
    const Goap::Action& run = d.mActions[static_cast<std::size_t>(a)];
    EXPECT_FALSE(HasFact(run.mPre, Key::Switch(225), 0));
}

// AO, the Stock Yards' path 4: through a bird portal any cell within two of the landing cell is a goal (Bot::NearPortalLanding): on its line, not
// farther out, not another line.
TEST(BotGoTo, TheLandingOfAPortalIsAnyCellWithinTwoOfIt)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(250, 313, 700, 313, 0));
    in.mLines.push_back(Line(250, 214, 700, 214, 0));
    NavGraph g;
    g.Build(in);
    const s32 to = g.NodeAt(400, 313, false);
    ASSERT_GE(to, 0);
    EXPECT_TRUE(Bot::Bot::NearPortalLanding(g, to, to));
    EXPECT_TRUE(Bot::Bot::NearPortalLanding(g, to, g.NodeAt(425, 313, false)));
    EXPECT_TRUE(Bot::Bot::NearPortalLanding(g, to, g.NodeAt(350, 313, false)));
    EXPECT_FALSE(Bot::Bot::NearPortalLanding(g, to, g.NodeAt(475, 313, false)));
    EXPECT_FALSE(Bot::Bot::NearPortalLanding(g, to, g.NodeAt(400, 214, false)));
}

// AO, the Stock Yards' path 4: a refuge run's start is the cell it is for or any cell of that floor from there on to the take-off, not behind it
// (Bot::ZoneRunStartCell).
TEST(BotGoTo, TheStartOfARefugeRunIsAnyCellOfTheFloorFromThereOnToTheTakeOff)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = RefugeRunDomain(270, 214, &a, g);
    ASSERT_GE(a, 0) << d.Text();
    const DomainStep& step = d.mSteps[static_cast<std::size_t>(d.mActions[static_cast<std::size_t>(a)].mTag)];
    const s32 from = step.mRunFrom - 1;
    const s32 jump = step.mRunIn - 1;
    const s32 off = g.Edges()[static_cast<std::size_t>(jump)].mFrom;
    EXPECT_TRUE(Bot::Bot::ZoneRunStartCell(g, from, jump, from));
    EXPECT_TRUE(Bot::Bot::ZoneRunStartCell(g, from, jump, off));
    const s32 mid = g.NodeAt((g.Nodes()[static_cast<std::size_t>(from)].mX + g.Nodes()[static_cast<std::size_t>(off)].mX) / 2, 313, false, 20);
    ASSERT_GE(mid, 0);
    EXPECT_TRUE(Bot::Bot::ZoneRunStartCell(g, from, jump, mid));
    // (behind the start, past the take-off, on another line, a bad jump)
    EXPECT_FALSE(Bot::Bot::ZoneRunStartCell(g, from, jump, g.NodeAt(g.Nodes()[static_cast<std::size_t>(from)].mX - 50, 313, false, 20)));
    EXPECT_FALSE(Bot::Bot::ZoneRunStartCell(g, from, jump, g.NodeAt(g.Nodes()[static_cast<std::size_t>(off)].mX + 50, 313, false, 20)));
    EXPECT_FALSE(Bot::Bot::ZoneRunStartCell(g, from, jump, g.NodeAt(520, 214, false, 10)));
    EXPECT_FALSE(Bot::Bot::ZoneRunStartCell(g, from, -1, mid));
}

// AO, the Stock Yards' path 4: a bird portal on the floor of a Slog that is after him and parked under his ledge: the dash into it, the portal
// chanted open from the ledge and a hop down and a run into it (Domain::Builder::AwakeSlogDashes, SlogPortalDashesOn). Not for one asleep, nor
// for one awake and calmed that is farther than 400 off him (AwakeSlogDashes' own conditions).
static Domain AwakeSlogDashDomain(bool chasing, bool asleep, s32 slogX, s32* actionIndex, NavGraph& g)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(250, 313, 700, 313, 0));
    in.mLines.push_back(Line(480, 214, 560, 214, 0));
    in.mLines.push_back(Line(1300, 313, 1500, 313, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 480, 217, 504, 322);
    hoist.mDir = 0;
    in.mFeatures.push_back(hoist);
    NavFeature portal = Feature(FeatureKind::ePortal, 288, 289, 312, 313);
    portal.mDir = 0;
    portal.mSwitch = 1;
    portal.mCamera = 0;
    portal.mDestCamera = 1;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 1350, 270, 1375, 313);
    out.mCamera = 1;
    in.mFeatures.push_back(out);
    g.Build(in);
    World world;
    SlogAt slog;
    slog.mX = slogX;
    slog.mY = 313;
    slog.mChasing = chasing;
    slog.mAsleep = asleep;
    world.mSlogs.push_back(slog);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlog, 9002, slogX - 12, 295, slogX + 12, 315));
    Domain d = Domain::Build(g, world, g.NodeAt(520, 214, false, 10), nullptr, false, true);
    *actionIndex = -1;
    for (std::size_t i = 0; i < d.mActions.size(); i++)
    {
        if (d.mActions[i].mName.find("Into the portal at") != std::string::npos && d.mActions[i].mName.find("past Slog#9002") != std::string::npos)
        {
            *actionIndex = static_cast<s32>(i);
        }
    }
    return d;
}

TEST(BotAoSaves, ADashIntoAPortalOnTheFloorOfAnAwakeSlogUnderHisLedgeIsBuilt)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = AwakeSlogDashDomain(true, false, 520, &a, g);
    ASSERT_GE(a, 0) << d.Text();
    const DomainStep& step = d.mSteps[static_cast<std::size_t>(d.mActions[static_cast<std::size_t>(a)].mTag)];
    EXPECT_EQ(step.mKind, StepKind::eSlogPortalDash);
    EXPECT_EQ(step.mEntity, 9002u);
    EXPECT_EQ(g.Edges()[static_cast<std::size_t>(step.mEdge)].mKind, EdgeKind::ePortal);
    EXPECT_EQ(g.Edges()[static_cast<std::size_t>(step.mOther)].mKind, EdgeKind::eHop);
}

TEST(BotAoSaves, NoDashIsBuiltPastASlogAsleep)
{
    NavGraph g;
    s32 a = -1;
    const Domain d = AwakeSlogDashDomain(false, true, 520, &a, g);
    EXPECT_LT(a, 0) << d.Text();
}

TEST(BotAoSaves, AnAwakeSlogIsOneToDashPastWhenAfterHimOrCalmedWithinFourHundredOfHim)
{
    EXPECT_TRUE(Domain::AwakeSlogHolds(true, true, 100, 900));
    EXPECT_TRUE(Domain::AwakeSlogHolds(true, false, 0, 900));
    EXPECT_TRUE(Domain::AwakeSlogHolds(false, true, 520, 400));
    EXPECT_TRUE(Domain::AwakeSlogHolds(false, true, 520, 120));
    EXPECT_FALSE(Domain::AwakeSlogHolds(false, true, 520, 119));
    EXPECT_FALSE(Domain::AwakeSlogHolds(false, false, 520, 400));
}

// AO, the Stock Yards' path 4, Secret E: the Slog drawn to under the perch by two running jumps is in time when it gets there kDrawLead frames
// after he hangs (Domain::DrawSlogInTime): the take-off at 3637 off a landing at 3512 with the Slog parked at 4100 is, with it close it is not,
// and a longer run past 50 to the take-off costs him frames.
TEST(BotAoSaves, TheSlogDrawnToUnderAPerchIsInTimeOnlyWhenItGetsThereAfterHeHangs)
{
    EXPECT_TRUE(Domain::DrawSlogInTime(3512, 3562, 3637, 4100));
    // (the Slog too near the perch)
    EXPECT_FALSE(Domain::DrawSlogInTime(3512, 3562, 3637, 3750));
    // (the same Slog, a longer run to the take-off)
    EXPECT_TRUE(Domain::DrawSlogInTime(3512, 3512, 3637, 3900));
    EXPECT_FALSE(Domain::DrawSlogInTime(3512, 3800, 3637, 3900));
}


// SY3: a bird portal's crossing with an awake Slig on the landing's screen is done where it lets him out (any cell within three of the
// landing, whatever the next step is, a walk or none): the walk back to the landing cell is time in the open. Not where none is awake.
// The Stock Yards' path 3: out at 340,313 for the cell 290, the chasers dropped onto his floor at 365 meanwhile.
TEST(BotGoTo, PortalLandingGoal_DoneWhereHeLandsWithAnAwakeSligOnTheScreen)
{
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
    const s32 land = g.NodeAt(662, 460, false);
    ASSERT_GE(land, 0);
    s32 edge = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Edges().size()); i++)
    {
        edge = g.Edges()[i].mKind == EdgeKind::ePortal && g.Edges()[i].mTo == land ? i : edge;
    }
    ASSERT_GE(edge, 0);
    const auto cell = [&g](s32 x)
    {
        return g.NodeAt(x, 460, false);
    };
    const auto only = [land](s32 n)
    {
        return n == land;
    };
    const std::function<bool(s32)> watched = GoToTask::PortalLandingGoal(g, edge, -1, only, true);
    EXPECT_TRUE(watched(land));
    EXPECT_TRUE(watched(cell(712)));
    EXPECT_FALSE(watched(cell(900)));
    const std::function<bool(s32)> unwatched = GoToTask::PortalLandingGoal(g, edge, -1, only, false);
    EXPECT_TRUE(unwatched(land));
    EXPECT_FALSE(unwatched(cell(712)));
}

// SY3: a Slig a spawner lets out chasing, on a floor with an end that falls onto the Mudokon's floor on its screen, counts among the Sligs
// of the rescue's way (ChaserDropsOnto); one whose floor has no way down there does not, nor one over a floor on another screen. The Stock
// Yards' path 3: the chasers walk the floor of 213 to its end at 440 and fall onto the floor of 314 by #7010.
TEST(BotAoSaves, Rescue_NotBegunWithAnAwakeSligAboutToDropOntoItsFloor)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 640;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(240, 314, 615, 314, 0));
    in.mLines.push_back(Line(440, 214, 615, 214, 0));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(380, 314, false);
    ASSERT_GE(mud, 0);
    EXPECT_TRUE(Domain::ChaserDropsOnto(g, 600, 214, false, {mud}));
    // (the floor it is on is the Mudokon's own: nothing to drop onto)
    EXPECT_FALSE(Domain::ChaserDropsOnto(g, 500, 314, false, {mud}));

    // And the Domain's plan: with such a chaser out and alive, the plain rescue of the Mudokon below wants the chaser dead, which nothing
    // here does: no plan for it. Without the chaser, or with a Slig that is no chaser, the rescue is planned as ever.
    const auto plan = [&](bool chaser, s32 inputs)
    {
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 7010, 380, 294, 404, 314));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 7001, 330, 270, 354, 314);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        if (chaser)
        {
            Entity slig = MakeEntity(EntityKind::eSlig, 7007, 590, 194, 614, 214);
            slig.mSwitch = 66;
            slig.mInputs[0] = inputs;
            slig.mLive = true;
            slig.mLiveX = 600;
            slig.mLiveY = 214;
            world.mEntities.push_back(slig);
        }
        const Domain d = Domain::Build(g, world, g.NodeAt(300, 314, false), nullptr, false, true);
        return Goap::Planner::Find(d.mStart, {{Key::Mud(7010), 1}}, d.mActions).mFound;
    };
    EXPECT_TRUE(plan(false, 0));
    EXPECT_TRUE(plan(true, 0));
    EXPECT_FALSE(plan(true, 1));
}

// SY3: one noise per listen: a Slig of his level and screen that listens to a noise of his (SligAt::mListening) holds back a hop, a running
// jump or a roll (GoToTask::ListeningSligOnLevel); not one that is not listening, one asleep or taken over, on another level or another
// screen. The Stock Yards' path 3, the mine field: a hop landed in the 120 frames the Slig of the bombs listens after the roll out was
// shot the frame after, in the invisible zone.
TEST(BotGoTo, Noise_NoSecondNoisyMoveWhileALevelSligListens)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 640;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 314, 615, 314, 0));
    in.mLines.push_back(Line(440, 214, 615, 214, 0));
    in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
    NavGraph g;
    g.Build(in);
    const NavNode& at = g.Nodes()[static_cast<std::size_t>(g.NodeAt(340, 314, false))];
    std::vector<SligAt> sligs = {GuardAt(500, 314, true, 30)};
    EXPECT_FALSE(GoToTask::ListeningSligOnLevel(g, sligs, at));
    sligs[0].mListening = true;
    EXPECT_TRUE(GoToTask::ListeningSligOnLevel(g, sligs, at));
    // (its back turned again: not listening)
    sligs[0].mListening = false;
    EXPECT_FALSE(GoToTask::ListeningSligOnLevel(g, sligs, at));
    // (another level, another screen, asleep, taken over)
    sligs[0].mListening = true;
    sligs[0].mY = 214;
    EXPECT_FALSE(GoToTask::ListeningSligOnLevel(g, sligs, at));
    sligs[0].mY = 314;
    sligs[0].mX = 1400;
    EXPECT_FALSE(GoToTask::ListeningSligOnLevel(g, sligs, at));
    sligs[0].mX = 500;
    sligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::ListeningSligOnLevel(g, sligs, at));
    sligs[0].mAsleep = false;
    sligs[0].mPossessed = true;
    EXPECT_FALSE(GoToTask::ListeningSligOnLevel(g, sligs, at));
}

// SY3: AO, no running jump up a hoist with a hazard (a mine) on his floor in its run or under its flight: the plain running jumps are not
// made so (mineAhead), these were. The Stock Yards' path 3: from a stand at 1464,315 up the hoist of 1539 he runs a cell and is on the
// mine of 1489, dead, "never a shot".
TEST(BotNav, NavGraph_NoHoistRunJumpWithAMineInItsRun)
{
    const auto jumps = [](bool mine)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        in.mLines.push_back(Line(1439, 214, 1639, 214, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 295);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        if (mine)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eHazard, 1485, 300, 1515, 320));
        }
        NavGraph g;
        g.Build(in);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            // (the cell he takes off from, e.mX, is the last he runs on: a mine there is under him)
            n += e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mTo].mY < 250 && g.Nodes()[e.mFrom].mY > 250 && g.Nodes()[e.mFrom].mX >= 1439 && g.Nodes()[e.mFrom].mX <= 1489 &&
                         (!mine || (e.mX >= 1479 && e.mX <= 1521))
                     ? 1
                     : 0;
        }
        return n;
    };
    EXPECT_GT(jumps(false), 0);
    EXPECT_EQ(jumps(true), 0);
}

// SY3: AO, the Stock Yards' path 3 as the game has it: the 315 floor with a row of mines along it (kind 8 of the real map, switches 9007..9025,
// 1328..1550) under the ledges of 214 with a hoist at each end of the gap between them (1453..1477 and 1528..1552). No running jump up a
// hoist is made from a cell that has a mine between it and the hoist's take-off (AddRunJumps' mineBetween): he would run onto it. Taken from
// the real nav: 7 edges (from 1414, 1439, 1464 to 1539,214; from 1539, 1564 to 1464,214, and two more) were there only without the check.
TEST(BotNav, NavGraph_NoHoistRunJumpFromACellWithAMineBetweenItAndTheHoist_RealMap)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1199, 214, 1477, 214, 0));
    in.mLines.push_back(Line(1228, 315, 1731, 315, 0));
    in.mLines.push_back(Line(1529, 214, 1696, 214, 0));
    in.mLines.push_back(Line(1303, 235, 1303, 290, 1));
    in.mLines.push_back(Line(1154, 288, 1305, 288, 3));
    in.mLines.push_back(Line(1577, 186, 1604, 186, 3));
    NavFeature left = Feature(FeatureKind::eHoist, 1453, 216, 1477, 319);
    left.mDir = 0;
    in.mFeatures.push_back(left);
    NavFeature right = Feature(FeatureKind::eHoist, 1528, 217, 1552, 320);
    right.mDir = 1;
    in.mFeatures.push_back(right);
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 1253, 216, 1563, 355));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 1603, 310, 1627, 334));
    const s32 mines[][3] = {{1328, 1352, 9007}, {1353, 1377, 9008}, {1403, 1427, 9009}, {1428, 1452, 9010}, {1477, 1501, 9011}, {1501, 1525, 9012}, {1526, 1550, 9025}};
    for (const auto& m : mines)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, m[0], 294, m[1], 318);
        mine.mSwitch = m[2];
        in.mFeatures.push_back(mine);
    }
    NavGraph g;
    g.Build(in);
    s32 up = 0;
    for (const NavEdge& e : g.Edges())
    {
        const NavNode& a = g.Nodes()[e.mFrom];
        const NavNode& b = g.Nodes()[e.mTo];
        // (taken off from a cell a mine is on, with no switch to wait for: the run is on it. A take-off short of the row, the flight over it, is the Rupture Farms return's, and fine)
        bool onAMine = false;
        for (const s32 mx : {1340, 1365, 1415, 1440, 1489, 1513, 1538})
        {
            onAMine = onAMine || std::abs(e.mX - mx) <= 6;
        }
        up += e.mKind == EdgeKind::eRunJump && a.mY > 250 && b.mY < 250 && a.mX >= 1400 && a.mX <= 1570 && onAMine && e.mRunUpClear < 0 ? 1 : 0;
    }
    // (with a row of mines of different switches in the way there is no one mine to wait for: cut. One mine with a switch is kept, marked with
    // it: NavGraph_AStandJumpUpAHoistOverAMineWithASwitchIsKeptUntilTheMineIsGone)
    EXPECT_EQ(up, 0);
}

// SY3: AO, the stand jump up a hoist from three cells before it (AddRunJumps, where a cell behind him is a hazard: no run-up) is not
// made with a mine between his cell and the hoist's: he runs on it. The Stock Yards' path 3, from 1464 up the hoist of 1539 over Mine#8011.
TEST(BotNav, NavGraph_NoStandJumpUpAHoistWithAMineBetween)
{
    const auto jumps = [](bool mineAhead, bool ae)
    {
        NavInput in;
        in.mIsAe = ae;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        in.mLines.push_back(Line(1439, 214, 1639, 214, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 295);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        // (behind him, so that there is no run-up: the stand jump is the one made)
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, 1410, 300, 1436, 320));
        if (mineAhead)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eHazard, 1485, 300, 1515, 320));
        }
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(1464, 315, false);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            n += e.mFrom == from && e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mTo].mY < 250 ? 1 : 0;
        }
        return n;
    };
    EXPECT_GT(jumps(false, false), 0);
    EXPECT_EQ(jumps(true, false), 0);
    // (AE: as it was)
    EXPECT_EQ(jumps(true, true), jumps(true, true));
}

// SY3: AO, up a hoist only with the backs of the Sligs of both floors turned (GoToTask::ClimbSortieWaits, SligBackFor): one of his own floor
// needs its back turned 20 frames, one of the floor above 60, or walking away with its beat's walk and pause ahead of it. A Slig that
// stands and turns on the spot by its timer (SligAt::mStandLeftNow, no beat) counts what is left of its stand and the turn. The Stock Yards'
// path 3, the climb at 1464 with Slig#8016 above facing left and Slig#8017 on his floor.
TEST(BotGoTo, HoistSortie_AoWaitsForTheBacksOfBothFloorsSligs)
{
    SligAt slig = GuardAt(1614, 314, true, 0);
    slig.mMotion = 0;
    // (facing him: wait)
    EXPECT_TRUE(GoToTask::ClimbSortieWaits(slig, false, 1464));
    // (back turned, 15 frames of its stand left and the turn: 25, enough for his own floor's 20, not for the floor above's 60)
    slig.mFacingLeft = false;
    slig.mStandLeftNow = 15;
    EXPECT_FALSE(GoToTask::ClimbSortieWaits(slig, false, 1464));
    EXPECT_TRUE(GoToTask::ClimbSortieWaits(slig, true, 1464));
    // (60 left)
    slig.mStandLeftNow = 60;
    EXPECT_FALSE(GoToTask::ClimbSortieWaits(slig, true, 1464));
    // (turning to face him, or its timer out: wait)
    slig.mStandLeftNow = 0;
    EXPECT_TRUE(GoToTask::ClimbSortieWaits(slig, false, 1464));
    slig.mStandLeftNow = 60;
    slig.mMotion = 5;
    EXPECT_TRUE(GoToTask::ClimbSortieWaits(slig, false, 1464));
    // (walking away with a long walk to the end of its beat ahead: enough for the floor above)
    slig.mMotion = 2;
    slig.mStandLeftNow = 0;
    slig.mBeatMin = 1264;
    slig.mBeatMax = 1639;
    slig.mX = 1500;
    slig.mFacingLeft = false;
    EXPECT_FALSE(GoToTask::ClimbSortieWaits(slig, true, 1464));
    slig.mX = 1630;
    EXPECT_TRUE(GoToTask::ClimbSortieWaits(slig, true, 1464));
}

// SY3: AO, a step onto another floor with an awake Slig on it (not taken over, on that floor's screen and height) costs more
// (Bot::AoSligFloorCost, EdgeCostFn); a step along his own floor, onto an empty one, or past a sleeping Slig does not. The Stock Yards' path
// 3: the leap from the landing's floor up the hoist of 440 to the floor of 213 under the Slig of 565 was the cheapest way on.
TEST(BotAoSaves, AStepOntoAFloorWithAnAwakeSligIsDear)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 640;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 314, 615, 314, 0));
    in.mLines.push_back(Line(440, 214, 615, 214, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 440, 214, 464, 295);
    hoist.mDir = 2;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const NavEdge* up = nullptr;
    const NavEdge* along = nullptr;
    for (const NavEdge& e : g.Edges())
    {
        const NavNode& from = g.Nodes()[static_cast<std::size_t>(e.mFrom)];
        const NavNode& to = g.Nodes()[static_cast<std::size_t>(e.mTo)];
        up = !up && from.mY > 250 && to.mY < 250 ? &e : up;
        along = !along && from.mY > 250 && to.mY > 250 && e.mKind == EdgeKind::eWalk ? &e : along;
    }
    ASSERT_NE(up, nullptr);
    ASSERT_NE(along, nullptr);
    std::vector<SligAt> sligs = {GuardAt(565, 214, true, 0)};
    EXPECT_GT(BotTestAccess::AoSligFloorCost(g, *up, sligs), 0);
    EXPECT_EQ(BotTestAccess::AoSligFloorCost(g, *along, sligs), 0);
    sligs[0].mAsleep = true;
    EXPECT_EQ(BotTestAccess::AoSligFloorCost(g, *up, sligs), 0);
    sligs[0].mAsleep = false;
    sligs[0].mPossessed = true;
    EXPECT_EQ(BotTestAccess::AoSligFloorCost(g, *up, sligs), 0);
    sligs[0].mPossessed = false;
    sligs[0].mX = 1500;
    EXPECT_EQ(BotTestAccess::AoSligFloorCost(g, *up, sligs), 0);
}

// AO, saving them, the Stock Yards' path 3: a host walked on to the Sligs of a screen shoots first the one that fires at a Slig
// taken over, from the floor it comes onto, then the others of the screen's other floors, one after the other. Not with more
// than one that fires at it (it is shot at once by the second), not without Mudokons to save.
TEST(BotAoSaves, HostSlig_ShootsTheSligsOfTheNextScreenBeforeItIsBlownUp)
{
    const Domain d = PairOnTwoFloors(true, 1);
    const Goap::Action* act = PairShootsOn(d, "4004");
    ASSERT_NE(act, nullptr);
    const auto gives = [](const Goap::Action& a, u32 id)
    {
        return std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(id), 2}) != a.mEffects.end();
    };
    EXPECT_TRUE(gives(*act, 4004));
    EXPECT_TRUE(gives(*act, 4005));
    EXPECT_TRUE(gives(*act, 4006));
    // (the nearest by the way first: from the top floor's end at 440 down to 440, 4005 at 464 is before 4006 at 564)
    ASSERT_EQ(d.mSteps[act->mTag].mTargetsAfter.size(), 2u);
    EXPECT_EQ(d.mSteps[act->mTag].mTarget, 4005u);
    EXPECT_EQ(d.mSteps[act->mTag].mTargetsAfter[0], 4006u);
    EXPECT_EQ(d.mSteps[act->mTag].mTargetsAfter[1], 4007u);
    // (and the same with the two of the lower floor Sligs a spawner let out and that are after him)
    const Domain chased = PairOnTwoFloors(true, 1, true);
    const Goap::Action* viaChasers = PairShootsOn(chased, "4004");
    ASSERT_NE(viaChasers, nullptr);
    EXPECT_TRUE(gives(*viaChasers, 4005));
    EXPECT_TRUE(gives(*viaChasers, 4006));
    EXPECT_EQ(chased.mSteps[viaChasers->mTag].mTargetsAfter.size(), 2u);
    EXPECT_EQ(PairShootsOn(PairOnTwoFloors(true, 2), "4004"), nullptr);
    EXPECT_EQ(PairShootsOn(PairOnTwoFloors(false, 1), "4004"), nullptr);
}

// AE: the bad ending (BDENDING) takes Abe away in the final Zulag just as the good one does: the run is over for every profile, not only
// those that save Mudokons (an `any` run waited there and reported stuck with 1429 deaths).
TEST(BotEnding, AbeGoneInTheFinalZulagEndsTheRunForEveryProfile)
{
    for (const ::Bot::Ending e : {::Bot::Ending::eAny, ::Bot::Ending::eSaveAll, ::Bot::Ending::eKillAll, ::Bot::Ending::eAverage})
    {
        EXPECT_TRUE(::Bot::Bot::GameEndedWithAbeGone(true, e, true, true, false, false, true));
    }
    EXPECT_FALSE(::Bot::Bot::GameEndedWithAbeGone(true, ::Bot::Ending::eAny, true, true, false, true, true));
    EXPECT_FALSE(::Bot::Bot::GameEndedWithAbeGone(true, ::Bot::Ending::eAny, true, true, false, false, false));
    EXPECT_FALSE(::Bot::Bot::GameEndedWithAbeGone(false, ::Bot::Ending::eAny, true, true, false, false, true));
}

// AO: no standing still for the first save while he rides at a run or a flying mine is on his screen (Scrabania's path 3, the bomb that
// came down on Elum at frame 24).
TEST(BotStart, NoStandingWaitForTheFirstSaveUnderAMovingBomb)
{
    ::Bot::BombCycle::Seen bomb;
    bomb.mX = 490 * 256;
    bomb.mY = 320 * 256;
    EXPECT_TRUE(::Bot::Bot::NoWaitForFirstSaveForWhatMoves(true, {}, 421, 320, false));
    EXPECT_TRUE(::Bot::Bot::NoWaitForFirstSaveForWhatMoves(false, {bomb}, 421, 320, false));
    bomb.mX = 5000 * 256;
    EXPECT_FALSE(::Bot::Bot::NoWaitForFirstSaveForWhatMoves(false, {bomb}, 421, 320, false));
    EXPECT_FALSE(::Bot::Bot::NoWaitForFirstSaveForWhatMoves(false, {}, 421, 320, false));
}

// A death with no save of the bot's own is waited out for the game's restart, then it is stuck.
TEST(BotDeath, ADeathWithNoCheckpointGoesOnFromTheGamesRestart)
{
    EXPECT_TRUE(::Bot::Bot::WaitsForTheGamesRestart(false, 1));
    EXPECT_TRUE(::Bot::Bot::WaitsForTheGamesRestart(false, 20));
    EXPECT_FALSE(::Bot::Bot::WaitsForTheGamesRestart(false, 21));
    EXPECT_FALSE(::Bot::Bot::WaitsForTheGamesRestart(true, 1));
}

// ---- AE Slig Barracks path 1 (aeb1): out of a shadow behind a Slig's back by its timer, a missed throw not repeated, a stall paid for ----

// A Slig that walks 87..187 on its floor (the boom machine room's)
static SligAt BoomSlig(s32 x, bool facingLeft, s32 motion)
{
    SligAt slig;
    slig.mX = x;
    slig.mY = 1240;
    slig.mFacingLeft = facingLeft;
    slig.mMotion = motion;
    slig.mSeen = true;
    slig.mBeatMin = 87;
    slig.mBeatMax = 187;
    return slig;
}

// He is at 112 in a shadow and goes right to the next one at 237 (125 px: 7 + 50 frames)
TEST(BotGoTo, OutBehindItsBack_ASligPastHimIsNotAhead)
{
    SligAt behind = BoomSlig(100, true, 2);
    behind.mPauseLeft = 50;
    // walking left away from him, 13 px from its end and a pause of 50: 4 + 50 + 10 >= 57
    EXPECT_TRUE(GoToTask::OutBehindItsBack(behind, 112, 237, 57));
    // one at 150 walking left, facing him
    SligAt facing = BoomSlig(150, true, 2);
    facing.mPauseLeft = 50;
    EXPECT_FALSE(GoToTask::OutBehindItsBack(facing, 112, 237, 57));
}

// The way takes as long as it takes: 112 to 237 with a roll for the last cell is ~100 frames, not the 57 of a steady walk. The Slig
// of 87 walking left 13 px from its end with a pause of 50 faces him again in 64 frames: seven deaths at 237 on RND 62.
TEST(BotGoTo, OutBehindItsBack_TheWayTakesAsLongAsItsEdgesSay)
{
    SligAt behind = BoomSlig(100, true, 2);
    behind.mPauseLeft = 50;
    EXPECT_TRUE(GoToTask::OutBehindItsBack(behind, 112, 237, 57));
    EXPECT_FALSE(GoToTask::OutBehindItsBack(behind, 112, 237, 100));
    behind.mPauseLeft = 90;
    EXPECT_TRUE(GoToTask::OutBehindItsBack(behind, 112, 237, 100));
}

TEST(BotGoTo, OutBehindItsBack_NotWhenItTurnsFirst)
{
    SligAt shortPause = BoomSlig(100, true, 2);
    shortPause.mPauseLeft = 5;
    EXPECT_FALSE(GoToTask::OutBehindItsBack(shortPause, 112, 237, 57));
    SligAt stood = BoomSlig(95, true, 0);
    stood.mPauseLeftNow = 60;
    EXPECT_TRUE(GoToTask::OutBehindItsBack(stood, 112, 237, 57));
    stood.mPauseLeftNow = 10;
    EXPECT_FALSE(GoToTask::OutBehindItsBack(stood, 112, 237, 57));
}

TEST(BotGoTo, OutBehindItsBack_ASligOnHisWayStillBlocks)
{
    // between him and the cover with its back to him, walking right: it turns at its end with him in front of it
    SligAt ahead = BoomSlig(160, false, 2);
    ahead.mPauseRight = 200;
    EXPECT_FALSE(GoToTask::OutBehindItsBack(ahead, 112, 237, 57));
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
    in.mIsAe = true;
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

TEST(BotTry, TryFailed_AStallIsCountedFromWhereHeLastGotOn)
{
    // a save 12 frames old, the try begun 5,000 frames ago: charged the 5,000
    EXPECT_EQ(::Bot::Bot::TryCost(12, 105000, 100000), 5000);
    // a try that began at the newest save: as before
    EXPECT_EQ(::Bot::Bot::TryCost(12, 100012, 100000), 12);
    // not known where it began
    EXPECT_EQ(::Bot::Bot::TryCost(12, 100012, 0), 12);
    // so the second stall of 5,000 frames spends the 6,000
    EXPECT_GT(::Bot::Bot::TryCost(12, 105000, 100000) * 2, 6000);
}

TEST(BotTry, PutMemoryBack_KeepsASwitchAStallGaveUp)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 375;
    in.mCamH = 260;
    in.mLines.push_back(Line(0, 1240, 400, 1240, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 200, 1240);
    EXPECT_TRUE(BotTestAccess::StallGivesUpThenPutBack(bot, 13, 15014));
}

TEST(BotGiveUp, AnActionTheGoalHasNoPlanWithoutIsTheOnlyWay)
{
    Goap::Action throwAt;
    throwAt.mName = "Throw";
    throwAt.mEffects = {{1, 1}};
    Goap::Action leave;
    leave.mName = "Leave";
    leave.mPre = {{1, 1}};
    leave.mEffects = {{2, 1}};
    const Goap::State start;
    const std::vector<Goap::Action> only = {throwAt, leave};
    EXPECT_FALSE(::Bot::Bot::PlanWithout(start, {{2, 1}}, only, 0));
    // a second way to the same fact: the first may be given up
    Goap::Action other = throwAt;
    other.mName = "Other";
    const std::vector<Goap::Action> two = {throwAt, leave, other};
    EXPECT_TRUE(::Bot::Bot::PlanWithout(start, {{2, 1}}, two, 0));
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

// An AE Slig that walks a beat (here 137..237, the throws in this flat room going further than the real room's) over a floor with a shadow at its left end, an orb on the screen and the boom machine's button inside
// the beat: one for a grenade, from the shadow of its own floor only, with a throw that covers the beat. With no orb, or the machine
// off its floor: none, as before.
TEST(BotGrenadeTargets, GrenadeTargets_AnAeSligWalkingABeatByAShadowUnderAnOrbIsThrownAt)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 368;
    in.mCamH = 240;
    in.mLines.push_back(Line(0, 1240, 367, 1240, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 25, 1100, 139, 1245));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 13001, 138, 1200, 162, 1240));
    world.mEntities.back().mInputs[1] = 2;
    Entity slig = MakeEntity(EntityKind::eSlig, 13005, 112, 1200, 162, 1240);
    slig.mBeatMin = 137;
    slig.mBeatMax = 237;
    world.mEntities.push_back(slig);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 13015, 330, 1210, 340, 1220));
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(in, world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_TRUE(targets[0].mFromShadow);
    ASSERT_FALSE(targets[0].mShots.empty());
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        EXPECT_TRUE(shot.mHidden);
        EXPECT_LE(shot.mX, 112);
        EXPECT_EQ(shot.mY, 1240);
        EXPECT_TRUE(Domain::CoversBeat(shot.mLandX, 137, 237, shot.mX, false, 15));
    }
    // no orb: gone by in the shadow, as today
    World noOrb = world;
    noOrb.mEntities.pop_back();
    EXPECT_TRUE(Domain::GrenadeTargets(in, noOrb).empty());
    // the machine on another floor, not in its beat: none
    World elsewhere = world;
    elsewhere.mEntities[0] = MakeEntity(EntityKind::eRockSack, 13001, 275, 1100, 299, 1140);
    elsewhere.mEntities[0].mInputs[1] = 2;
    EXPECT_TRUE(Domain::GrenadeTargets(in, elsewhere).empty());
}

// A save made with a Slig awake on his screen is only taken in cover: a hidden cell, or off the height of the Slig.
TEST(BotCheckpoint, Checkpoint_AWatchedSaveOnlyInCover)
{
    SligAt slig = BoomSlig(150, true, 2);
    const std::vector<const SligAt*> awake = {&slig};
    // (through what the save function calls, with its arguments)
    EXPECT_TRUE(::Bot::Bot::SaveWaitsForCover(true, true, false, false, 1240, false, awake));
    EXPECT_FALSE(::Bot::Bot::SaveWaitsForCover(true, true, false, true, 1240, false, awake));
    EXPECT_FALSE(::Bot::Bot::SaveWaitsForCover(true, true, false, false, 1140, false, awake));
    EXPECT_FALSE(::Bot::Bot::SaveWaitsForCover(true, true, true, false, 1240, false, awake));
    EXPECT_FALSE(::Bot::Bot::SaveWaitsForCover(false, true, false, false, 1240, false, awake));
    EXPECT_FALSE(::Bot::Bot::SaveWaitsForCover(true, false, false, false, 1240, false, awake));
    EXPECT_FALSE(::Bot::Bot::SaveInCover(false, 1240, false, awake));
    EXPECT_TRUE(::Bot::Bot::SaveInCover(true, 1240, false, awake));
    EXPECT_TRUE(::Bot::Bot::SaveInCover(false, 1140, false, awake));
    // none awake: any
    EXPECT_TRUE(::Bot::Bot::SaveInCover(false, 1240, false, {}));
}

// A roll to the cover on the Slig's screen is heard: it is round in 12 frames, whatever its timer says
TEST(BotGoTo, OutBehindItsBack_ARollIsHeard)
{
    SligAt behind = BoomSlig(100, true, 2);
    behind.mPauseLeft = 90;
    EXPECT_TRUE(GoToTask::OutBehindItsBack(behind, 112, 237, 57, false));
    EXPECT_FALSE(GoToTask::OutBehindItsBack(behind, 112, 237, 57, true));
}

// The other Slig, a little past the edge of his screen walking in and facing him: it is on the screen before he is in the cover. Walking
// out with a long way to go and its pause at the end, it is not back in time.
TEST(BotGoTo, OutBehindItsBack_ASligOffTheScreenComingBack)
{
    SligAt coming;
    coming.mX = 388;
    coming.mY = 1240;
    coming.mFacingLeft = true;
    coming.mMotion = 2;
    coming.mSeen = true;
    coming.mBeatMin = 287;
    coming.mBeatMax = 537;
    EXPECT_TRUE(GoToTask::ComesBackBefore(coming, 112, 0, 368, 76));
    SligAt going = coming;
    going.mX = 537;
    going.mFacingLeft = false;
    going.mMotion = 2;
    going.mPauseRight = 30;
    EXPECT_FALSE(GoToTask::ComesBackBefore(going, 112, 0, 368, 76));
}

// A Slig the map gives no beat, seen to walk 137..237: one for the grenade from the shadow all the same (Bot hands the beat as walked
// on in SligAt::mLearnedMin/Max)
TEST(BotGrenadeTargets, GrenadeTargets_ABeatAsWalkedDoesWhereTheMapGivesNone)
{
    NavInput in;
    in.mIsAe = true;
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

// The danger of a beat the grenade is got in (mA 5) is shut on the way out of it and not on the way in
TEST(BotNav, ADangerOfFiveIsShutOnTheWayOutOnly)
{
    NavInput in;
    in.mIsAe = true;
    in.mCamW = 368;
    in.mCamH = 240;
    in.mLines.push_back(Line(0, 1240, 367, 1240, 0));
    NavFeature f = Feature(FeatureKind::eDanger, 50, 1210, 212, 1270);
    f.mA = 5;
    f.mSwitch = 900;
    in.mFeatures.push_back(f);
    NavGraph nav;
    nav.Build(in);
    const s32 inside = nav.NodeAt(212, 1240, false, 12);
    const s32 outside = nav.NodeAt(237, 1240, false, 12);
    ASSERT_GE(inside, 0);
    ASSERT_GE(outside, 0);
    bool out = false;
    bool into = false;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mFrom == inside && e.mTo == outside)
        {
            out = e.mClear >= 0;
        }
        if (e.mFrom == outside && e.mTo == inside)
        {
            into = e.mClear >= 0;
        }
    }
    EXPECT_TRUE(out);
    EXPECT_FALSE(into);
}

// AE, the Mudomo vault's path 15, Secret 17: no checkpoint while he crouches in a corner under a drill for Fleeches (Bot::NoSaveInShelter). The
// Fleeches come down at the drills' phase of when they were set loose: a save inside the corner replayed the same death eight times, f=238515.
TEST(BotDrillShelter, NoCheckpointWhileCrouchedInTheCornerForFleeches)
{
    EXPECT_TRUE(::Bot::Bot::NoSaveInShelter(true, true, true));
    EXPECT_FALSE(::Bot::Bot::NoSaveInShelter(true, true, false));
    EXPECT_FALSE(::Bot::Bot::NoSaveInShelter(true, false, true));
    EXPECT_FALSE(::Bot::Bot::NoSaveInShelter(false, true, true));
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

// AE, the Mines' path 5: a blind Mudokon sent back to its chiselling (brain 1) by a Slig's word is not following, whatever the game's follow flag
// says (World::FollowsAbe): it is told again, not waited for.
TEST(BotMudokons, ABlindWorkerBackAtItsChisellingIsNotFollowing)
{
    EXPECT_TRUE(::Bot::World::FollowsAbe(true, 4));
    EXPECT_FALSE(::Bot::World::FollowsAbe(true, 1));
    EXPECT_FALSE(::Bot::World::FollowsAbe(false, 4));
}

// AO: the stand jump up a hoist over a mine that has a switch is kept, marked with it (NavEdge::mRunUpClear, so a Condition on that switch):
// open once the mine is gone. With a mine that can't be got rid of (no switch) it is cut out, as before.
TEST(BotNav, NavGraph_AStandJumpUpAHoistOverAMineWithASwitchIsKeptUntilTheMineIsGone)
{
    const auto edge = [](s32 mineSwitch, s32* sw)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        in.mLines.push_back(Line(1439, 214, 1639, 214, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 295);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, 1410, 300, 1436, 320));
        NavFeature ahead = Feature(FeatureKind::eHazard, 1485, 300, 1515, 320);
        ahead.mSwitch = mineSwitch;
        in.mFeatures.push_back(ahead);
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(1464, 315, false);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == from && e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mTo].mY < 250)
            {
                n++;
                s32 value = 0;
                EXPECT_TRUE(g.Condition(e, sw, &value));
            }
        }
        return n;
    };
    s32 sw = 0;
    EXPECT_GT(edge(9011, &sw), 0);
    EXPECT_EQ(sw, 9011);
    EXPECT_EQ(edge(0, &sw), 0);
}

// AO save_all: a Slig he would have to wait for under a hoist is in the way of the crossing as one he has fled from is: the beat way is wanted
// then (BeatWayTask::Wanted) over a floor of several screens that the Slig's beat spans. Without the note, and with no flight: not.
TEST(BotBeatWay, ASligWaitedForUnderAHoistIsInTheWayAsOneFledFromIs)
{
    const auto wanted = [](bool noted, bool fled)
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 3000, 313, 0));
        NavGraph probe;
        probe.Build(in);
        BotTestAccess::Set(bot, in, true, probe.Nodes()[NodeNear(probe, 200, 313)].mX, 313);
        SligAt s;
        s.mX = 1500;
        s.mY = 313;
        s.mId = 9003;
        s.mBeatMin = 300;
        s.mBeatMax = 2600;
        BotTestAccess::SetSligs(bot, {s});
        World& world = BotTestAccess::TheWorld(bot);
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 9003, 1488, 273, 1512, 313));
        if (noted)
        {
            world.mSligsInTheWay.insert(9003);
        }
        if (fled)
        {
            world.mSligsFled[9003] = 1;
        }
        return BeatWayTask::Wanted(bot, NodeNear(bot.Nav(), 2800, 313));
    };
    EXPECT_TRUE(wanted(true, false));
    EXPECT_TRUE(wanted(false, true));
    EXPECT_FALSE(wanted(false, false));
}

// AO save_all: under a hoist the Sligs' waits (ClimbSortieWaits) make the crossing planned again once, from that very cell, noting the Slig
// as in the way for the beat way (the step ends done): the second time it is the wait as it was. The Stock Yards' path 2, from 4486,319.
TEST(BotGoTo, AHoistWaitedForIsFirstGivenToTheBeatWayAndThenWaitedFor)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
    in.mLines.push_back(Line(1540, 214, 1700, 214, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 315);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph probe;
    probe.Build(in);
    s32 under = -1;
    s32 top = -1;
    for (const NavEdge& e : probe.Edges())
    {
        if (e.mKind == EdgeKind::eHoistUp)
        {
            under = e.mFrom;
            top = e.mTo;
        }
    }
    ASSERT_GE(under, 0);
    BotTestAccess::Set(bot, in, true, probe.Nodes()[under].mX, probe.Nodes()[under].mY);
    SligAt slig = GuardAt(1614, 214, true, 0);
    slig.mMotion = 0;
    slig.mId = 9003;
    BotTestAccess::SetSligs(bot, {slig});
    const s32 to = top;
    GoToTask task("up", [to](s32 n)
                  { return n == to; });
    const TaskStep first = task.Next(bot, "");
    EXPECT_EQ(first.mKind, TaskStep::Kind::eDone);
    EXPECT_EQ(bot.GetWorld().mSligsInTheWay.count(9003), 1u);
    GoToTask again("up", [to](s32 n)
                   { return n == to; });
    const TaskStep second = again.Next(bot, "");
    EXPECT_EQ(second.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(second.mPrim.mBits & static_cast<u32>(Btn::eUp), 0u);
}

// AE: a Slig that RUNS (Motion_4_Running) with its back to him has its time to the end of its beat counted like a walking one's, at its run
// speed: a grid cell in 4 frames, not 9 (Slig.cpp, mVelX). The Mines' path 5, at 2612 with the Slig at 2624 facing right, beat 2550..2775.
TEST(BotGoTo, ARunningSligsBackTimeIsCountedAtItsRunSpeed)
{
    SligAt slig;
    slig.mX = 1000;
    slig.mFacingLeft = false;
    slig.mBeatMin = 800;
    slig.mBeatMax = 1400;
    slig.mPauseRight = 20;
    slig.mMotion = 2;
    // (walking: 400 px to the end at 2.75 a frame, 145 frames, 20 pause, 10 turn: 175)
    EXPECT_TRUE(GoToTask::OutBehindItsBack(slig, 700, 300, 170, false));
    EXPECT_FALSE(GoToTask::OutBehindItsBack(slig, 700, 300, 180, false));
    // (running: 4/9 of the walk's frames: 64 + 30 = 94)
    slig.mMotion = 4;
    EXPECT_TRUE(GoToTask::OutBehindItsBack(slig, 700, 300, 90, false));
    EXPECT_FALSE(GoToTask::OutBehindItsBack(slig, 700, 300, 100, false));
}

// AE: a wired Mudokon is slapped only when it stands alone in its cell: stood with another, the slap lands on the first of them every time
// (Abe::Motion_62_Punch). Two cells on and a wait, again, up to 8 steps. The Mines' path 1 (both followers on 4662) and Zulag 13's five.
TEST(BotRecruit, Slap_NotWithAnotherInTheCell)
{
    bool pressed = false;
    s32 slaps = 0;
    s32 steps = 0;
    EXPECT_EQ(RecruitTask::SlapChoice(true, pressed, slaps, steps), RecruitTask::SlapWhat::eStepApart);
    EXPECT_EQ(RecruitTask::SlapChoice(true, pressed, slaps, steps), RecruitTask::SlapWhat::eSettle);
    EXPECT_EQ(RecruitTask::SlapChoice(true, pressed, slaps, steps), RecruitTask::SlapWhat::eStepApart);
    EXPECT_FALSE(pressed);
    EXPECT_EQ(slaps, 0);
    // (apart now: slapped)
    EXPECT_EQ(RecruitTask::SlapChoice(false, pressed, slaps, steps), RecruitTask::SlapWhat::eSlap);
    EXPECT_TRUE(pressed);
    // (and they never settle apart: given up on, with its own reason, not as "wired")
    bool p2 = false;
    s32 s2 = 0;
    s32 st2 = 0;
    RecruitTask::SlapWhat last = RecruitTask::SlapWhat::eSlap;
    for (s32 i = 0; i < 9; i++)
    {
        last = RecruitTask::SlapChoice(true, p2, s2, st2);
    }
    EXPECT_EQ(last, RecruitTask::SlapWhat::eGiveUpShared);
}

// AE: a slap counts as landed by the target's own state: pressed, and the target is wired still with another Mudokon in its cell now, it landed
// on that one: counted back, so that three slaps that did not touch it are not "the gas is still on it".
TEST(BotRecruit, Slap_LandedByTargetState)
{
    bool pressed = false;
    s32 slaps = 0;
    s32 steps = 0;
    for (s32 i = 0; i < 2; i++)
    {
        EXPECT_EQ(RecruitTask::SlapChoice(false, pressed, slaps, steps), RecruitTask::SlapWhat::eSlap);
    }
    // (two slaps pressed, the target alone and still wired: the gas is still on it)
    EXPECT_EQ(RecruitTask::SlapChoice(false, pressed, slaps, steps), RecruitTask::SlapWhat::eGiveUpWired);
    // (but a slap pressed that has another Mudokon in the cell now was not its: not counted)
    pressed = true;
    slaps = 2;
    steps = 0;
    EXPECT_NE(RecruitTask::SlapChoice(true, pressed, slaps, steps), RecruitTask::SlapWhat::eGiveUpWired);
    EXPECT_EQ(slaps, 1);
}

// AE, saving them: a wired follower is not taken onto the screen of a sleeping Slig (a run is a noise that wakes it within 6 cells), but over a screen
// with none, with it not wired, or in AO.
TEST(BotGoTo, Rescue_NoWiredFollowerPastASleeper)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 640;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 400, 1900, 400, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 21004, 100, 360, 124, 400);
    mud.mLive = true;
    mud.mFollowing = true;
    mud.mMood = MudMood::eWired;
    world.mEntities.push_back(mud);
    SligAt slig;
    slig.mX = 900;
    slig.mY = 400;
    slig.mAsleep = true;
    world.mSligs.push_back(slig);
    const s32 from = g.CameraOf(500, 395);
    const s32 to = g.CameraOf(900, 395);
    EXPECT_TRUE(GoToTask::WiredFollowerPastASleeper(world, true, from, to, g));
    EXPECT_FALSE(GoToTask::WiredFollowerPastASleeper(world, true, to, to, g));
    EXPECT_FALSE(GoToTask::WiredFollowerPastASleeper(world, false, from, to, g));
    world.mEntities[0].mMood = MudMood::eNormal;
    EXPECT_FALSE(GoToTask::WiredFollowerPastASleeper(world, true, from, to, g));
    world.mEntities[0].mMood = MudMood::eWired;
    world.mSligs[0].mAsleep = false;
    EXPECT_FALSE(GoToTask::WiredFollowerPastASleeper(world, true, from, to, g));
}

// AE, saving them: a Mudokon dies under a rescue of another (or in the same blast as Abe): that is not a death of the rescue, its count stays.
// Where no dead Mudokon could be read, or in AO, or Abe's own death: as before.
TEST(BotGiveUp, ADeathOfAnotherMudokonIsNotTheRescuesOwn)
{
    const std::string rescueA = "Rescue Mudokon#1005 via BirdPortal#11000";
    EXPECT_FALSE(BotTestAccess::DeathIsTasks(true, true, true, rescueA, {1006}));
    EXPECT_TRUE(BotTestAccess::DeathIsTasks(true, true, true, rescueA, {1005}));
    EXPECT_TRUE(BotTestAccess::DeathIsTasks(true, true, true, rescueA, {1006, 1005}));
    // (#1005 is not #10050)
    EXPECT_FALSE(BotTestAccess::DeathIsTasks(true, true, true, "Rescue Mudokon#10050 via BirdPortal#11000", {1005}));
    EXPECT_TRUE(BotTestAccess::DeathIsTasks(true, true, true, rescueA, {}));
    EXPECT_TRUE(BotTestAccess::DeathIsTasks(true, true, false, rescueA, {1006}));
    EXPECT_TRUE(BotTestAccess::DeathIsTasks(false, true, true, rescueA, {1006}));
    // (not endless: Abe died on this very spot in the action before with another's, it is its own, he is the one shot at)
    EXPECT_FALSE(BotTestAccess::DeathIsTasks(true, true, true, rescueA, {1006}, false));
    EXPECT_TRUE(BotTestAccess::DeathIsTasks(true, true, true, rescueA, {1006}, true));
}

// AE: the sleepers the map has count whether seen or not, within the Slig's own wake-up distance (6 cells here) and the follower's stopping way:
// the slap and the recruit of a wired follower are outside it (BackFromSleeper), and a step apart goes the other way (SleeperBy).
TEST(BotRecruit, ASleepingSligOfTheMapIsKeptFarFromTheSlapOfAWiredFollower)
{
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 19000, 4300, 840, 4324, 880);
    slig.mState = 1;
    slig.mInputs[2] = 6;
    world.mEntities.push_back(slig);
    s32 at = 0;
    // (150 + 2 cells (50): inside up to 200)
    EXPECT_TRUE(RecruitTask::SleeperBy(world, 4487, 879, false, 2, at));
    EXPECT_EQ(at, 4312);
    EXPECT_FALSE(RecruitTask::SleeperBy(world, 4520, 879, false, 2, at));
    // (another floor, another scale)
    EXPECT_FALSE(RecruitTask::SleeperBy(world, 4487, 979, false, 2, at));
    EXPECT_FALSE(RecruitTask::SleeperBy(world, 4487, 879, true, 2, at));
    // (back to the first cell outside, on his side: 4312 + 9 cells = 4537)
    EXPECT_EQ(RecruitTask::BackFromSleeper(world, 4487, 879, 4462, false), 4537);
    EXPECT_EQ(RecruitTask::BackFromSleeper(world, 4600, 879, 4620, false), -1);
    // (the Mudokon inside, he outside: still back)
    EXPECT_EQ(RecruitTask::BackFromSleeper(world, 4560, 879, 4462, false), 4537);
    // (awake in the game: no zone)
    SligAt live;
    live.mId = 19000;
    live.mX = 4312;
    live.mY = 880;
    live.mAsleep = false;
    world.mSligs.push_back(live);
    EXPECT_EQ(RecruitTask::BackFromSleeper(world, 4487, 879, 4462, false), -1);
}

TEST(BotGoTo, Rescue_NoWiredFollowerPastASleeperOfTheMapNotSeenYet)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 640;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 400, 1900, 400, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 21004, 100, 360, 124, 400);
    mud.mLive = true;
    mud.mFollowing = true;
    mud.mMood = MudMood::eWired;
    world.mEntities.push_back(mud);
    Entity slig = MakeEntity(EntityKind::eSlig, 19000, 888, 360, 912, 400);
    slig.mState = 1;
    world.mEntities.push_back(slig);
    EXPECT_TRUE(GoToTask::WiredFollowerPastASleeper(world, true, g.CameraOf(500, 395), g.CameraOf(900, 395), g));
    world.mEntities[1].mState = 0;
    EXPECT_FALSE(GoToTask::WiredFollowerPastASleeper(world, true, g.CameraOf(500, 395), g.CameraOf(900, 395), g));
}

// AE, the Mudanchee hub's Secret 13: a lever is pulled from the side he arrives on, by frames, the turn counted (UseTask::SideByFrames,
// EndOfWay). The lever of 912 with cells 887 (pulled facing right) and 937 (facing left): he lands at 937 running right off the end of
// a floor above, the way to 937 ends with the fall and the way to 887 with two cells walked left.
TEST(BotUse, ALeverIsPulledFromTheSideHeArrivesOn)
{
    UseTask::SideWay left;
    left.mCells = 2;
    left.mArrivesFacingLeft = true;
    left.mPullFacingLeft = false;
    UseTask::SideWay right;
    right.mCells = 0;
    right.mArrivesFacingLeft = false;
    right.mPullFacingLeft = true;
    // (a turn and the pull against two cells and a turn: today's 79 frames against 30)
    EXPECT_EQ(UseTask::SideByFrames(left, right, -1), 1);
    // (landed facing it: no turn)
    right.mArrivesFacingLeft = true;
    EXPECT_EQ(UseTask::SideByFrames(left, right, -1), 1);
    // (on the left side already, facing it)
    left.mCells = 0;
    left.mArrivesFacingLeft = false;
    right.mCells = 2;
    right.mArrivesFacingLeft = false;
    EXPECT_EQ(UseTask::SideByFrames(left, right, 1), -1);
    // (landed from a drop run off the end to the right, one cell each way: the one on is a walk on, the one back a turn first)
    left.mCells = 1;
    left.mTurnFirst = true;
    left.mArrivesFacingLeft = true;
    left.mPullFacingLeft = false;
    right.mCells = 1;
    right.mTurnFirst = false;
    right.mArrivesFacingLeft = false;
    right.mPullFacingLeft = true;
    EXPECT_EQ(UseTask::SideByFrames(left, right, -1), 1);
    // (a tie is the side asked for)
    left.mTurnFirst = false;
    left.mCells = 1;
    right.mCells = 1;
    left.mArrivesFacingLeft = true;
    right.mArrivesFacingLeft = false;
    EXPECT_EQ(UseTask::SideByFrames(left, right, 1), 1);
    EXPECT_EQ(UseTask::SideByFrames(left, right, -1), -1);
}

// AE, the Mudanchee hub's Secret 13: words by the hearer's state (SecretMudsTask::WordsFor). Followers get no hello and no follow me; before a
// leg they must not follow they are told "wait" where they stand and hear it; the ones waiting get hello and follow me only when wanted.
TEST(BotSecretMuds, WordsByTheHearersState)
{
    using Words = SecretMudsTask::Words;
    // (a leg ahead they must not follow, on his screen: wait, said where they stand, to followers and to those at their work)
    EXPECT_EQ(SecretMudsTask::WordsFor(true, true, true, true), Words::eWait);
    EXPECT_EQ(SecretMudsTask::WordsFor(false, true, true, true), Words::eWait);
    // (off his screen they hear nothing)
    EXPECT_EQ(SecretMudsTask::WordsFor(true, false, true, true), Words::eNothing);
    // (no such leg: followers get nothing, the ones not following get hello and follow me when wanted)
    EXPECT_EQ(SecretMudsTask::WordsFor(true, true, false, true), Words::eNothing);
    EXPECT_EQ(SecretMudsTask::WordsFor(false, true, false, true), Words::eHelloThenFollowMe);
    EXPECT_EQ(SecretMudsTask::WordsFor(false, true, false, false), Words::eNothing);
}

// AE, Mudanchee's Secret 13, the timed errand (research/ae_fleech_plan.md 1a, 1c). Each rule below fails without its change.

// The walk out of a landing: what is held as he lands from a fall is the next edge's walk, else nothing (GoToTask::LandWalkBits)
TEST(BotErrand, ALandingIsWalkedOutOfIntoTheNextWalk)
{
    NavEdge right;
    right.mKind = EdgeKind::eWalk;
    right.mLeft = false;
    NavEdge left = right;
    left.mLeft = true;
    NavEdge fall = right;
    fall.mKind = EdgeKind::eFall;
    EXPECT_EQ(GoToTask::LandWalkBits(&right), static_cast<u32>(Btn::eRight));
    EXPECT_EQ(GoToTask::LandWalkBits(&left), static_cast<u32>(Btn::eLeft));
    EXPECT_EQ(GoToTask::LandWalkBits(&fall), 0u);
    EXPECT_EQ(GoToTask::LandWalkBits(nullptr), 0u);
}

// The run into a roll under a row of drills: the roll is pressed 3.5 cells before the end of it (887 for a roll to 1012), not 2
TEST(BotErrand, ARollUnderDrillsBeginsThreeAndAHalfCellsBeforeItsEnd)
{
    EXPECT_EQ(GoToTask::RollBy(1012, 1, 25), 925);
    EXPECT_EQ(GoToTask::RollBy(787, -1, 25), 874);
}

// The run before the roll is on his feet: a drill tip that is clear of a crouched box and not of a standing one is under the run
// (the first cells), not the roll (the model took all of it as rolled: died at 868, the drill of 874 on its way up)
TEST(BotErrand, TheRunBeforeARollIsUprightUnderTheDrills)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(787, 1240, 1012, 1240, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SweepAt tip;
    tip.mId = 1;
    tip.mX1 = 874;
    tip.mX2 = 898;
    tip.mY1 = 1182;
    tip.mY2 = 1188;
    tip.mVertical = true;
    tip.mPhase = 1;
    tip.mShutAt.assign(300, 0);
    world.mSweeps.push_back(tip);
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(g.NodeAt(787, 1240, false), g.NodeAt(912, 1240, false), nullptr, path));
    // (rolled all the way, a box 34 high: under the tip)
    EXPECT_TRUE(GoToTask::SweepsClear(g, world, path, path.size(), 0, true, false, 0, 0, 3));
    // (the first four cells run upright, to 887: his head is in it)
    EXPECT_FALSE(GoToTask::SweepsClear(g, world, path, path.size(), 0, true, false, 0, 4, 3));
}

// The cell Mudokons that wait on a floor over his are fetched to: 36 or more past the end they walk off, the way they walk
TEST(BotErrand, FetchedToACellBeyondTheEndTheyWalkOff)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(825, 1140, 960, 1140, 0));
    in.mLines.push_back(Line(700, 1240, 1100, 1240, 0));
    NavGraph g;
    g.Build(in);
    const s32 lower = g.Nodes()[g.NodeAt(787, 1240, false)].mLine;
    const NavEdge* fall = nullptr;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::eFall && e.mLeft && g.Nodes()[e.mFrom].mY == 1140 && (!fall || g.Nodes()[e.mFrom].mX < g.Nodes()[fall->mFrom].mX))
        {
            fall = &e;
        }
    }
    ASSERT_NE(fall, nullptr);
    const s32 stand = GoToTask::FetchStand(g, *fall, lower, false);
    ASSERT_GE(stand, 0);
    const s32 end = g.Nodes()[fall->mFrom].mX;
    EXPECT_GE(end - g.Nodes()[stand].mX, 36);
    EXPECT_LT(end - g.Nodes()[stand].mX, 36 + 25);
    EXPECT_EQ(g.Nodes()[stand].mLine, lower);
}

// Walked in off a hoist's top under a drill that goes over his head: the top cell counts for the first 9 frames, the next cell for the
// 9 after (the walk in 9, down under it by the 17th), not the 26 it was taken for
TEST(BotErrand, TheLedgeWalkInIsTimedByTheMeasuredFrames)
{
    SweepAt tip;
    tip.mId = 1;
    tip.mX1 = 1031;
    tip.mX2 = 1043;
    tip.mY1 = 1090;
    tip.mY2 = 1100;
    tip.mVertical = true;
    tip.mPhase = 1;
    // (over the next cell for the first 8 frames only: he is not on it yet)
    tip.mShutAt.assign(300, 1);
    std::fill(tip.mShutAt.begin(), tip.mShutAt.begin() + 9, 0);
    EXPECT_FALSE(GoToTask::WalkInGot(tip, 1012, 1037, 1139, 60));
    // (over it at the 12th frame: where he stands in it)
    tip.mShutAt.assign(300, 1);
    std::fill(tip.mShutAt.begin() + 12, tip.mShutAt.begin() + 14, 0);
    EXPECT_TRUE(GoToTask::WalkInGot(tip, 1012, 1037, 1139, 60));
    // (and over it from the 19th: crouched by then)
    tip.mShutAt.assign(300, 1);
    std::fill(tip.mShutAt.begin() + 19, tip.mShutAt.end(), 0);
    EXPECT_FALSE(GoToTask::WalkInGot(tip, 1012, 1037, 1139, 60));
}

// The fetch stays while a Mudokon is up on its floor, then 12 frames for the landing, and gives up after 300 (SecretMudsTask::FetchWaits)
TEST(BotErrand, TheFetchWaitsTillTheyAreDownAndLanded)
{
    s32 landed = 0;
    EXPECT_TRUE(SecretMudsTask::FetchWaits(true, 10, landed));
    EXPECT_TRUE(SecretMudsTask::FetchWaits(true, 200, landed));
    EXPECT_EQ(landed, 0);
    s32 frames = 0;
    while (SecretMudsTask::FetchWaits(false, 210 + frames, landed))
    {
        frames++;
    }
    EXPECT_EQ(frames, 12);
    landed = 0;
    EXPECT_TRUE(SecretMudsTask::FetchWaits(true, 300, landed)); // gave up waiting for them: the landing count runs
    EXPECT_EQ(landed, 1);
}

// AE, saving them: the leave from a cover is timed for what follows the leap too where it lands him in the open: the turn and the walk
// on to the next cover. FeeCo's path 4, the hoist down from the cover of 1212,620 to the open floor of 720 and on to the cover of 1262:
// timed for 50 frames, 76 taken, shot dead on arriving at 1262 (Abe died there 7 times).
TEST(BotGoTo, TheLeaveFromACoverCountsTheWalkOnFromWhereItLandsInTheOpen)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(1187, 620, 1337, 620, 0));
    in.mLines.push_back(Line(1150, 720, 1400, 720, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 1160, 560, 1337, 622));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 1175, 624, 1199, 720));
    in.mFeatures.back().mDir = 1;
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 1237, 660, 1330, 722));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(1187, 620, false);
    const s32 landed = g.NodeAt(1187, 720, false);
    const s32 cover = g.NodeAt(1262, 720, false);
    ASSERT_GE(top, 0) << g.Text();
    ASSERT_GE(landed, 0) << g.Text();
    ASSERT_GE(cover, 0) << g.Text();
    ASSERT_TRUE(g.Nodes()[top].mZCover) << g.Text();
    ASSERT_FALSE(g.Nodes()[landed].mZCover) << g.Text();
    ASSERT_TRUE(g.Nodes()[cover].mZCover) << g.Text();
    const NavEdge* down = FindEdge(g, top, landed, EdgeKind::eHoistDown);
    ASSERT_NE(down, nullptr) << g.Text();
    std::vector<s32> path{static_cast<s32>(down - &g.Edges()[0])};
    std::vector<s32> toCover;
    ASSERT_TRUE(g.FindPath(landed, cover, [](const NavEdge& e) { return e.mCost; }, toCover)) << g.Text();
    path.insert(path.end(), toCover.begin(), toCover.end());
    // (turned round, then 75 px at 2.5 a frame: 12 + 30)
    EXPECT_GE(GoToTask::OpenChainAfterLeap(g, path, 0), 30) << g.Text();
    // (landing in a cover: the leap is all there is to time)
    EXPECT_EQ(GoToTask::OpenChainAfterLeap(g, toCover, toCover.size() - 1), 0);
}

// ---- AE, saving them (ae2): a Mudokon's death is not "it killed Abe" ----

TEST(BotGiveUp, AMudokonIsNotLedUnderAFlyingSlig)
{
    FlierAt flier;
    flier.mX = 1390;
    flier.mY = 1463;
    const std::vector<FlierAt> about{flier};
    EXPECT_TRUE(RescueTask::FlierOverLead(about, 1587, 1287, 1500));
    // well past the stretch, or a floor away
    EXPECT_FALSE(RescueTask::FlierOverLead(about, 2000, 1800, 1500));
    EXPECT_FALSE(RescueTask::FlierOverLead(about, 1587, 1287, 1900));
    EXPECT_FALSE(RescueTask::FlierOverLead({}, 1587, 1287, 1500));
}

// ---- AE, saving them (ae2): a crossing goes in a gap of a flying Slig's round ----

// A flier lapping a loop above a floor: seen when it faces the floor point on its screen, over 140 frames of a lap
static std::vector<FlierFlight::FoePose> RoundForTest(s32 lapFrames, s32 seesFrom, s32 seesTo, s32 x)
{
    std::vector<FlierFlight::FoePose> poses;
    for (s32 f = 0; f < 900; f++)
    {
        const s32 t = f % lapFrames;
        FlierFlight::FoePose p;
        p.mX = x + 400;
        p.mY = 1460;
        // facing the crossing (left of it) only between seesFrom and seesTo of each lap
        p.mLeft = t >= seesFrom && t < seesTo;
        poses.push_back(p);
    }
    return poses;
}

TEST(BotFlierFlight, ACrossingWaitsForTheGapOfARoundThenGoes)
{
    const auto camOf = [](s32, s32) { return 1; };
    const std::vector<NavLine> none;
    // seen for the first 70 frames of 140: the crossing of 300 px (120 frames) starts the frame the gap opens
    const std::vector<std::vector<FlierFlight::FoePose>> rounds{RoundForTest(140, 0, 70, 1200)};
    const s32 delay = FlierFlight::CrossingDelay(none, rounds, 1000, 1100, 1500, 250, 5, 300, camOf);
    EXPECT_GT(delay, 0);
    // begun then it is not seen over the crossing (40 frames)
    for (s32 m = 0; m < 40; m++)
    {
        EXPECT_FALSE(FlierFlight::FoeSeesAt(none, rounds[0][static_cast<std::size_t>(delay + m)], 1000 + m * 2, 1500, camOf)) << m;
    }
}

TEST(BotFlierFlight, ACrossingNeverWaitsForEverWhenTheRoundHasNoGapLongEnough)
{
    const auto camOf = [](s32, s32) { return 1; };
    const std::vector<NavLine> none;
    // the gap is 20 frames of 140: a crossing of 300 px does not fit
    const std::vector<std::vector<FlierFlight::FoePose>> rounds{RoundForTest(140, 0, 120, 1200)};
    EXPECT_EQ(FlierFlight::CrossingDelay(none, rounds, 1000, 1300, 1500, 250, 5, 300, camOf), -1);
    // and with none that sees it at all: now
    EXPECT_EQ(FlierFlight::CrossingDelay(none, {RoundForTest(140, 0, 0, 1200)}, 1000, 1300, 1500, 250, 5, 300, camOf), 0);
}

// Barracks' path 10, #6028: a lead out of a cover with one following does not go at the frame where Sligs still see it
TEST(BotGoTo, ALeadWithOneFollowingDoesNotGoWhereSligsStillSeeItAtBest)
{
    EXPECT_TRUE(GoToTask::LeadWaitsAtBest(true, 2, 0));
    // Abe alone goes at the best frame, as ever
    EXPECT_FALSE(GoToTask::LeadWaitsAtBest(false, 2, 0));
    // none see it: go
    EXPECT_FALSE(GoToTask::LeadWaitsAtBest(true, 0, 0));
    // and not for ever
    EXPECT_FALSE(GoToTask::LeadWaitsAtBest(true, 2, 1500));
}

// Barracks' path 10, s3 r176: "stop it" said at the edge of a cover shows the arm to the Sligs: it is said from where the arm is in cover too
TEST(BotGoTo, AWordIsNotSaidWhereTheArmShowsBeyondTheCover)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 400, 400, 400, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 90, 330, 150, 402));
    NavGraph g;
    g.Build(in);
    // 13 px each way fits (he is in the cover at 140), 26 on the side he faces does not at the edge
    EXPECT_FALSE(GoToTask::SpeechShows(g, 120, 400, false));
    EXPECT_TRUE(GoToTask::SpeechShows(g, 140, 400, false));
    // facing left it is the left side: at 105 it shows, at 125 it does not
    EXPECT_TRUE(GoToTask::SpeechShows(g, 105, 400, true));
    EXPECT_FALSE(GoToTask::SpeechShows(g, 125, 400, true));
}

// Plan 1b L2: a leg ends only where his whole box is in one cover. The run carries 100 px: from 437 it lands on 537, whose box 524..550 is
// 2 px out of the cover that ends at 548 (the old stop of 75 px landed there too); from 412 it lands on 512, a stop
TEST(BotLead, ALegEndsOnlyWhereHisWholeBoxIsInOneCover)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 480, 800, 480, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 375, 400, 548, 482));
    NavGraph g;
    g.Build(in);
    EXPECT_FALSE(GoToTask::LeadRunStop(g, 537, 480, 100));
    EXPECT_TRUE(GoToTask::LeadRunStop(g, 512, 480, 100));
    EXPECT_FALSE(GoToTask::LeadRunStop(g, 512, 480, 75));
}

// A hold in progress goes on while he is not settled (hurt in the cover by a bullet, motion 7): else the rest of the walk takes him out of the cover
// to the next one in the sight of both Sligs (s2 r0 f=437166, from 437 to 512, the follower shot on the way)
TEST(BotLead, AHoldGoesOnWhileHeIsNotSettled)
{
    EXPECT_TRUE(GoToTask::LeadHoldKeeps(true, 437044, false));
    EXPECT_FALSE(GoToTask::LeadHoldKeeps(true, 437044, true));
    EXPECT_FALSE(GoToTask::LeadHoldKeeps(true, -1, false));
    EXPECT_FALSE(GoToTask::LeadHoldKeeps(false, 437044, false));
}

// The legs are from cover to cover: a step to a place whose whole box is in the same cover is free (no window), the leg out of the cover
// begins at the last such place (437 -> 512, then 512 -> 612; the whole 437 -> 612 asked for 71 certain frames and never had them)
TEST(BotLead, AStepInsideOneCoverIsFreeAndTheLegBeginsAtTheLastPlaceOfIt)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 480, 800, 480, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 375, 400, 548, 482));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 587, 400, 640, 482));
    NavGraph g;
    g.Build(in);
    EXPECT_TRUE(GoToTask::StepStaysInCover(g, 462, 480, 437, 480));
    EXPECT_TRUE(GoToTask::StepStaysInCover(g, 512, 480, 487, 480));
    EXPECT_FALSE(GoToTask::StepStaysInCover(g, 537, 480, 512, 480));
    EXPECT_FALSE(GoToTask::StepStaysInCover(g, 612, 480, 587, 480));
}

// Plan 1b L1: the word of a hold is owed by the follower's idle frames: the first 100 frames into the hold, then every 250 (not at the frames
// that are multiples of 250 of the hold, which a crouched Abe misses for good)
TEST(BotLead, TheWordOfAHoldIsOwedByTheFollowersIdleFrames)
{
    EXPECT_FALSE(GoToTask::LeadWordDue(1099, 1000, -5));
    EXPECT_TRUE(GoToTask::LeadWordDue(1100, 1000, -5));
    EXPECT_FALSE(GoToTask::LeadWordDue(1349, 1000, 1100));
    EXPECT_TRUE(GoToTask::LeadWordDue(1350, 1000, 1100));
    // still owed at 1333 when he was crouched at 1250
    EXPECT_TRUE(GoToTask::LeadWordDue(1333, 1000, 1000 - 1));
}

// Barracks 10, research/ae_barracks3_plan.md 1a: the crossing owner. A leg of 100 px is 39 frames walked and 22 run (run held 6 frames for 4
// cells, at rest on the cell after 22 frames); it goes when it is certain that no Slig can look for the leg and the margin of 10, as the
// walk if that fits, else the short run, else it holds; a leg that has no run (too short, a lift) holds when the walk does not fit
TEST(BotGoTo, TheCrossingGoesAsTheWalkOrTheShortRunWhichTheCertainFramesLet)
{
    EXPECT_EQ(GoToTask::LeadWalkFrames(100), 39);
    EXPECT_EQ(GoToTask::LeadRunFrames(100), 22);
    EXPECT_EQ(GoToTask::LeadRunFrames(25), -1);
    // 44 certain frames: the walk (39 + 5)
    EXPECT_EQ(GoToTask::LeadChoose(44, 22, 39), 1);
    // 27..43: only the run (22 + 5)
    EXPECT_EQ(GoToTask::LeadChoose(43, 22, 39), 2);
    EXPECT_EQ(GoToTask::LeadChoose(27, 22, 39), 2);
    // fewer: none, held for a window
    EXPECT_EQ(GoToTask::LeadChoose(26, 22, 39), 0);
    // a lift has no run: held where the walk's frames do not fit
    EXPECT_EQ(GoToTask::LeadChoose(47, -1, 43), 0);
    EXPECT_EQ(GoToTask::LeadChoose(48, -1, 43), 1);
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

// AE, Barracks' first path: hung from the ledge of 2087,1739 under the Slig at 2137 that waits for a noise (Brain_33_Paused: no timer, it never
// turns by itself), he waited 3,000 frames for it to turn its back and came up blind. It is never waited for: with its back to him the
// answer is the other Sligs' part, facing him the hang fails at once.
static SligAt NoiseGuardAt(s32 x, bool facingLeft)
{
    SligAt slig = GuardAt(x, 200, facingLeft, 0);
    slig.mWaitsForNoise = true;
    return slig;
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

TEST(BotSligGuard, UpBehind_NoiseWaiter_TheOthersWindowIsTheWholePiece)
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

// AE, saving them: the walk out of a landing is not made towards an awake Slog of the floor, Brewery 14's drop under PullRing#3008:
// landed at 1287,460 with the Slog at 1320, the walk to the right led into it (18 deaths).
TEST(BotGoTo, TheWalkOutOfALandingIsNotMadeTowardsAnAwakeSlog)
{
    SlogAt slog;
    slog.mX = 1320;
    slog.mY = 460;
    slog.mAsleep = false;
    const std::vector<SlogAt> slogs{slog};
    EXPECT_TRUE(GoToTask::SlogAheadOfLandWalk(slogs, 1287, 460, false, false));
    // (the Slog behind him: the walk is made)
    EXPECT_FALSE(GoToTask::SlogAheadOfLandWalk(slogs, 1287, 460, false, true));
    // (far, another floor, asleep, another scale)
    EXPECT_FALSE(GoToTask::SlogAheadOfLandWalk(slogs, 1000, 460, false, false));
    EXPECT_FALSE(GoToTask::SlogAheadOfLandWalk(slogs, 1287, 360, false, false));
    slogs.front();
    SlogAt asleep = slog;
    asleep.mAsleep = true;
    EXPECT_FALSE(GoToTask::SlogAheadOfLandWalk(std::vector<SlogAt>{asleep}, 1287, 460, false, false));
    EXPECT_FALSE(GoToTask::SlogAheadOfLandWalk(slogs, 1287, 460, true, false));
}

// ---- AE Mines 5, stage two: the ride that begins with Sligs of its track alive (research/ae_mines5_plan.md 15.1, 15.9) ----

// A car in the mine of path 5 at x going right, a blind Mudokon and a UXB behind the Sligs' beat, the second beam over 2825..2927, the Sligs
static void MinesRide(::Bot::Bot& bot, s32 carX, bool sligs)
{
    NavInput in = MinesFiveInput();
    in.mLines.push_back(Line(2100, 720, 3400, 720, 0));
    BotTestAccess::Set(bot, in, true, carX, 719);
    World& world = BotTestAccess::TheWorld(bot);
    Entity car = MineCarAt2287();
    car.mLive = true;
    car.mLiveX = carX;
    car.mLiveY = 719;
    car.mState = 1;
    world.mEntities.push_back(car);
    Entity mud = MakeEntity(EntityKind::eMudokon, 10005, 2925, 680, 2950, 724);
    mud.mBlind = true;
    world.mEntities.push_back(mud);
    world.mEntities.push_back(MakeEntity(EntityKind::eUxb, 9100, 2875, 700, 2900, 719));
    BeamArea area;
    area.mX1 = 2825;
    area.mX2 = 2927;
    area.mY1 = 660;
    area.mY2 = 722;
    area.mAlarm = 5;
    world.mBeamAreas.push_back(area);
    if (sligs)
    {
        BotTestAccess::SetSligs(bot, {MinesSligAt(2587, true, 0, 220, 200), MinesSligAt(2737, false, 0, 30, 20)});
    }
}

static void MovesCar(::Bot::Bot& bot, s32 x)
{
    for (Entity& e : BotTestAccess::TheWorld(bot).mEntities)
    {
        if (e.mKind == EntityKind::eMineCar)
        {
            e.mLiveX = x;
        }
    }
}

// The car comes to the first screen of the Mudokons' with both Sligs of 2550..2775 alive: it is not stopped for a way out (no Action press);
// it is parked in it while the alarm sounds, then the pass is made to the cell short of the second beam (2825): let go of at 2725
TEST(BotRideCar, Ride_NotDoneWhileASligOfItsTrackLives)
{
    ::Bot::Bot bot;
    MinesRide(bot, 2575, true);
    World& world = BotTestAccess::TheWorld(bot);
    world.mSwitches[5] = 1;
    const NavGraph& nav = bot.Nav();
    const s32 dest = nav.NodeAt(3312, 720, false, 30);
    ASSERT_GE(dest, 0);
    RideCarTask task(2000, dest);
    bool pressedOut = false;
    bool heldRight = false;
    s32 x = 2575;
    // parked: the alarm is on, the car stands: no key at all
    for (s32 i = 0; i < 20; i++)
    {
        const TaskStep step = task.Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim) << i;
        pressedOut = pressedOut || PressesBtn(step, Btn::eAction);
        heldRight = heldRight || PressesBtn(step, Btn::eRight);
    }
    EXPECT_FALSE(pressedOut);
    EXPECT_FALSE(heldRight) << "the pass began with the alarm on";
    EXPECT_EQ(task.PassPhaseNow(), RideCarTask::PassPhase::eAlarm);
    // the alarm is off: the pass, the key held to the cell and let go of there
    world.mSwitches[5] = 0;
    for (s32 i = 0; i < 80 && x < 2725; i++)
    {
        const TaskStep step = task.Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim) << i;
        pressedOut = pressedOut || PressesBtn(step, Btn::eAction);
        heldRight = heldRight || PressesBtn(step, Btn::eRight);
        if (PressesBtn(step, Btn::eRight))
        {
            x += 20;
            MovesCar(bot, x);
        }
    }
    EXPECT_TRUE(heldRight);
    EXPECT_FALSE(pressedOut);
    EXPECT_EQ(task.PassHoldTo(), 2725);
}

// The last cell short of what it must not touch: the beam of 2825 comes before the UXB of 2887 and the Mudokon of 2937 (and each of them alone
// would put it at its own cell)
TEST(BotRideCar, Ride_StopsLastCellShortOfWhatItMustNotTouch)
{
    ::Bot::Bot bot;
    MinesRide(bot, 2575, true);
    const s32 dest = bot.Nav().NodeAt(3312, 720, false, 30);
    RideCarTask task(2000, dest);
    task.Next(bot, "");
    task.Next(bot, "");
    EXPECT_EQ(task.PassHoldTo(), 2725);
    // no beam: the UXB of 2887
    ::Bot::Bot other;
    MinesRide(other, 2575, true);
    BotTestAccess::TheWorld(other).mBeamAreas.clear();
    RideCarTask second(2000, dest);
    second.Next(other, "");
    second.Next(other, "");
    EXPECT_EQ(second.PassHoldTo(), 2887 - 100);
}

// The Sligs gone (none of the track alive): the ride ends here as it did, stopped for the Mudokon: no pass
TEST(BotRideCar, Ride_NoPassWithNoSligOfTheTrack)
{
    ::Bot::Bot bot;
    MinesRide(bot, 2575, false);
    const s32 dest = bot.Nav().NodeAt(3312, 720, false, 30);
    RideCarTask task(2000, dest);
    bool pressedOut = false;
    for (s32 i = 0; i < 12; i++)
    {
        pressedOut = pressedOut || PressesBtn(task.Next(bot, ""), Btn::eAction);
    }
    EXPECT_TRUE(pressedOut);
    EXPECT_EQ(task.PassPhaseNow(), RideCarTask::PassPhase::eNone);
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

TEST(BotBeamHolds, NotInsideABegunMove)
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

// The AE slap is a Press, as AO's: held till it begins, never a timed hold with a tail
TEST(BotDisarm, AeSlapIsAPress_DoneBySeenOffNeverSlapsOff)
{
    ::Bot::Bot bot;
    NavInput in = MinesFiveInput();
    in.mLines.push_back(Line(2100, 720, 3400, 720, 0));
    BotTestAccess::Set(bot, in, true, 2862, 719);
    BotTestAccess::Crouch(bot, true);
    BotTestAccess::FaceLeft(bot, false);
    World& world = BotTestAccess::TheWorld(bot);
    UxbAt uxb;
    uxb.mX = 2887;
    uxb.mY = 719;
    world.mUxbs.push_back(uxb);
    DisarmTask task(2887, 719, false, bot.Nav().NodeAt(2862, 719, false, 30));
    bool pressed = false;
    TaskStep first;
    for (s32 i = 0; i < 6 && !pressed; i++)
    {
        // red, then its light goes green: the slap is on that frame
        world.mUxbs[0].mGreen = i >= 2;
        first = task.Next(bot, "");
        pressed = PressesBtn(first, Btn::eAction);
    }
    ASSERT_TRUE(pressed);
    EXPECT_EQ(first.mPrim.mKind, Prim::Kind::ePress);
    // seen off: done, and not a press at one that is off
    world.mUxbs[0].mOff = true;
    world.mUxbs[0].mGreen = false;
    for (s32 i = 0; i < 20; i++)
    {
        const TaskStep step = task.Next(bot, "");
        EXPECT_FALSE(PressesBtn(step, Btn::eAction)) << i;
        if (step.mKind == TaskStep::Kind::eDone)
        {
            break;
        }
    }
}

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

TEST(BotBeamAct, SlapNeedsGreenAndBeamAwayForItsLength)
{
    for (const bool beamNear : {true, false})
    {
        ::Bot::Bot bot;
        DisarmAt2887(bot, false);
        BeamAtX(bot, beamNear ? 2880 : 2790);
        DisarmTask task(2887, 719, false, bot.Nav().NodeAt(2862, 719, false, 30));
        bool pressed = false;
        for (s32 i = 0; i < 6; i++)
        {
            BotTestAccess::TheWorld(bot).mUxbs[0].mGreen = i >= 2 && i < 4;
            pressed = pressed || PressesBtn(task.Next(bot, ""), Btn::eAction);
        }
        EXPECT_EQ(pressed, !beamNear) << beamNear;
    }
}

TEST(BotBeamAct, StandUpWaitsCrouchedForTheBeam)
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

// Section 16 (2): a leg begun in a window that is certain for as long as it lasts is not broken off by the flee reflex
TEST(BotFlee, NotBrokenOffInACertainWindow)
{
    ::Bot::Bot bot;
    NavInput in = MinesFiveInput();
    in.mLines.push_back(Line(2100, 720, 3400, 720, 0));
    in.mLines.push_back(Line(2500, 560, 2800, 560, 0));
    in.mLines.push_back(Line(2780, 560, 2780, 720, 0));
    BotTestAccess::Set(bot, in, true, 2762, 719);
    BotTestAccess::SetSligs(bot, {GuardAt(2914, 719, true, 2)});
    const bool without = BotTestAccess::Flees(bot);
    bot.KeepOnUntil(BotTestAccess::AbeFrame(bot) + 80);
    EXPECT_FALSE(BotTestAccess::Flees(bot));
    EXPECT_TRUE(without) << "the reflex has nothing to break off here";
    // (and the leg over, the reflex is back at once: the keep-on is the leg's own frames, not a number)
    BotTestAccess::TheWorld(bot);
    BotTestAccess::Put(bot, 2762, 719);
    bot.KeepOnUntil(0);
    EXPECT_TRUE(BotTestAccess::Flees(bot));
}

// Section 16.3: a walk in its loop is let go of only at a footfall and then stops: held for a beam that is due in the next 13 frames only, he
// walked on 45 px into it. A beam behind him gaining 1.3 px a frame is on him in 24 frames: he stops now
TEST(BotBeamHolds, AWalkInItsLoopStopsForABeamComingUpBehind)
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

// Section 17: no count of frames opens the gate of a word said from a ledge to a Mudokon on the Sligs' floor: with a Slig always facing him
// the errand fails with its cause (kNoWindow) and never speaks. Today the wait ran out after 6,000 frames and the word was said.
TEST(BotRescue, ARemoteWordIsNeverSaidBecauseTheWaitRanOut)
{
    ::Bot::Bot bot;
    NavInput in = MinesFiveInput();
    in.mLines.push_back(Line(2100, 720, 3400, 720, 0));
    in.mLines.push_back(Line(2290, 620, 2330, 620, 0));
    BotTestAccess::Set(bot, in, true, 2312, 620);
    World& world = BotTestAccess::TheWorld(bot);
    Entity mud = MakeEntity(EntityKind::eMudokon, 9000, 2475, 680, 2500, 719);
    mud.mBlind = true;
    mud.mLive = true;
    mud.mLiveX = 2487;
    mud.mLiveY = 719;
    mud.mState = 101;
    world.mEntities.push_back(mud);
    // (a Slig on the Mudokon's floor, walking his way: never quiet)
    BotTestAccess::SetSligs(bot, {MinesSligAt(2640, true, 2, 30)});
    RecruitTask task(9000);
    task.SetRemote(true);
    bool spoke = false;
    bool failedForNoWindow = false;
    for (s32 i = 0; i < 4000 && !failedForNoWindow; i++)
    {
        const TaskStep step = task.Next(bot, "");
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            failedForNoWindow = (step.mFlags & FailFlag::kNoWindow) != 0;
            if (!failedForNoWindow)
            {
                break;
            }
        }
        spoke = spoke || (step.mKind == TaskStep::Kind::ePrim && (step.mPrim.mBits & (Btn::eSpeak1 | Btn::eSpeak2 | Btn::eSpeak3 | Btn::eSpeak4 | Btn::eSpeak5 | Btn::eSpeak6 | Btn::eSpeak7 | Btn::eSpeak8)) != 0);
    }
    EXPECT_FALSE(spoke);
    EXPECT_TRUE(failedForNoWindow);
}

// Section 17.2: a word is an act with a length (hello and follow me as one piece, 95 frames): said only when no awake Slig of the floor has its
// own point on the screen shown for all of it, by its real speed, its stand timer and the ends of its beat
TEST(BotTasks, QuietForWordCountsTheSligsWayBackOntoTheScreen)
{
    std::vector<SligAt> sligs(1);
    sligs[0].mX = 2700;
    sligs[0].mY = 719;
    sligs[0].mFacingLeft = false;
    sligs[0].mBeatMin = 2587;
    sligs[0].mBeatMax = 2737;
    sligs[0].mPauseRight = 30;
    const std::vector<SligBeat> beats;
    // (walking east to its end at 2737 and back to the screen's edge of 2650: 12 + 30 + 8 + 29)
    EXPECT_EQ(World::QuietForWord(sligs, beats, 719, false, 2225, 2650), 79);
    // (standing out a stand of 60 by its timer at its end: 20 more than the 30 of the pause: the timer is read, not the pause)
    sligs[0].mX = 2737;
    sligs[0].mPauseLeftNow = 60;
    EXPECT_EQ(World::QuietForWord(sligs, beats, 719, false, 2225, 2650), 60 + 8 + 29);
    // (coming this way: its distance to the screen)
    sligs[0].mFacingLeft = true;
    sligs[0].mPauseLeftNow = 0;
    EXPECT_EQ(World::QuietForWord(sligs, beats, 719, false, 2225, 2650), (2737 - 2650) / 3);
    // (on the screen now: none; another floor or asleep: all the quiet there is)
    sligs[0].mX = 2600;
    EXPECT_EQ(World::QuietForWord(sligs, beats, 719, false, 2225, 2650), 0);
    sligs[0].mY = 520;
    EXPECT_GT(World::QuietForWord(sligs, beats, 719, false, 2225, 2650), 10000);
}

// Section 16.5: a blind Mudokon standing beside the car (its box reaches 25 behind) is not left there for the push: the car is stopped for it
// as for one ahead, and it is led back. Two cells behind it is clear of the box.
TEST(BotRideCar, Ride_NoPushWithAMudokonStandingBesideTheCar)
{
    for (const s32 behind : {25, 50})
    {
        ::Bot::Bot bot;
        MinesRide(bot, 2762, false);
        World& world = BotTestAccess::TheWorld(bot);
        // (none ahead: the one MinesRide puts at 2925 is taken away)
        for (std::size_t i = world.mEntities.size(); i-- > 0;)
        {
            if (world.mEntities[i].mId == 10005)
            {
                world.mEntities.erase(world.mEntities.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
        Entity mud = MakeEntity(EntityKind::eMudokon, 10006, 2762 - behind - 12, 680, 2762 - behind + 12, 724);
        mud.mBlind = true;
        world.mEntities.push_back(mud);
        const s32 dest = bot.Nav().NodeAt(3312, 720, false, 30);
        RideCarTask task(2000, dest);
        bool stops = false;
        for (s32 i = 0; i < 8; i++)
        {
            stops = stops || PressesBtn(task.Next(bot, ""), Btn::eAction);
        }
        EXPECT_EQ(stops, behind == 25) << behind;
    }
}

// Section 17: a Mudokon standing behind the car is led further back, not past it: "behind" is the side away from where the car is to go, whatever side
// of it the Mudokon stands on (the lead was to 2862, east of the car of 2762, for #10006 at 2737, and the way round never ended)
TEST(BotRescue, ABlindOneBesideTheCarIsLedFurtherBackNotPastIt)
{
    Entity car = MakeEntity(EntityKind::eMineCar, 2000, 2737, 680, 2787, 719);
    car.mLive = true;
    car.mLiveX = 2762;
    car.mLiveY = 719;
    Entity mud = MakeEntity(EntityKind::eMudokon, 10006, 2725, 680, 2750, 724);
    RescueTask task(10006, 11000);
    task.LeadBehindFor(1);
    EXPECT_FALSE(task.LedBehind(car, mud, 2737));
    EXPECT_FALSE(task.LedBehind(car, mud, 2812));
    EXPECT_TRUE(task.LedBehind(car, mud, 2712));
}

// The Scrabanian Temple's path 1, Secret Area A (R4): a Slig walked into the zone between two Slog kennels past a UXB on its way is
// planned with the UXB turned off first (the UXB's fact is a precondition of the walk), not left out for the hazard.
TEST(BotAoSaves, AKennelZoneWalkPastAUxbIsPlannedWithTheUxbTurnedOffFirst)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(86, 319, 753, 319, 0));
    in.mLines.push_back(Line(1126, 319, 1793, 319, 0));
    // (Abe on the ledge over the Slig, as Scrabania's arrival ledge)
    in.mLines.push_back(Line(1500, 213, 1620, 213, 0));
    NavFeature uxb = Feature(FeatureKind::eHazard, 1328, 295, 1352, 319);
    uxb.mSwitch = 8005;
    in.mFeatures.push_back(uxb);
    for (const s32 sw : {52, 51})
    {
        NavFeature zone = Feature(FeatureKind::eSwitchZone, 428, 295, 625, 319);
        zone.mSwitch = sw;
        in.mFeatures.push_back(zone);
    }
    NavGraph g;
    g.Build(in);
    relive::Path_TLV none;
    World world;
    world.mSlogSpawners.push_back(std::array<s32, 4>{634, 319, 52, 10});
    world.mSlogSpawners.push_back(std::array<s32, 4>{291, 319, 51, 10});
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 1488, 279, 1512, 319));
    world.mTlvs.push_back(&none);
    const s32 abe = g.NodeAt(1589, 213, false);
    ASSERT_GE(abe, 0) << g.Text();
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const Goap::Action* walk = nullptr;
    for (const Goap::Action& act : d.mActions)
    {
        if (act.mName.find("walk it into the zone of the Slog kennels") != std::string::npos)
        {
            walk = &act;
        }
    }
    ASSERT_NE(walk, nullptr) << d.Text();
    EXPECT_TRUE(HasFact(walk->mPre, Key::Switch(8005), 1)) << walk->mName;
    EXPECT_TRUE(HasFact(walk->mEffects, Key::Switch(World::KennelSwitch(0)), 1)) << walk->mName;
}

// The Scrabanian Temple's path 1, Secret Area A: UXB#7005 at 1340 at the end of Slig#7000's beat of 1389..1539, with the shadow of
// 1364..1440 beside it (hidden cells 1389 and 1414). The slap from 1364 is done from the shadow at 1389 only in the frames the Slig's
// back is turned for the whole job: out, crouched, the slap, up and back (BeatWayTask::SlapPoses, Unshot).
static NavInput UxbBeatFloor()
{
    NavInput in;
    in.mIsAe = false;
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

// The Scrabanian Temple's path 1, #8003 at 340,215 and #8007 at 390,214 on the ledge of 86..404 over the floor of 319: from the ledge the
// other is nearer from any cell that is not by the bird portal (doves), so the hello is told from the floor under it, where #8003 is
// the nearest (RecruitTask::AoHelloCellOff).
TEST(BotAoSaves, ATwoMudokonsOnALedgeAreToldHelloFromTheFloorUnderTheNearer)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(86, 215, 404, 215, 0));
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eMudokon, 8003, 328, 175, 352, 215);
    a.mLive = true;
    a.mLiveX = 340;
    a.mLiveY = 215;
    Entity b = MakeEntity(EntityKind::eMudokon, 8007, 378, 175, 402, 214);
    b.mLive = true;
    b.mLiveX = 390;
    b.mLiveY = 214;
    world.mEntities = {a, b};
    const s32 mudNode = g.NodeAt(340, 215, false);
    ASSERT_GE(mudNode, 0) << g.Text();
    const s32 cell = ::Bot::RecruitTask::AoHelloCellOff(g, world, mudNode, 8003, 340, 215, false);
    ASSERT_GE(cell, 0) << g.Text();
    EXPECT_EQ(g.Nodes()[cell].mY, 319);
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, g.Nodes()[cell].mX, g.Nodes()[cell].mY, 8003), 0u);
    EXPECT_LE(std::abs(g.Nodes()[cell].mX - 340), 25);
    // (and #8007, nearer to the right: its cell is under it, not under #8003)
    const s32 cell7 = ::Bot::RecruitTask::AoHelloCellOff(g, world, g.NodeAt(390, 214, false), 8007, 390, 214, false);
    ASSERT_GE(cell7, 0);
    EXPECT_GT(g.Nodes()[cell7].mX, g.Nodes()[cell].mX);
    // (not under it if a Scrab is on that floor, seen or only known from the map: the hello is not worth a stay on its floor. Stock Yards 6's walkway
    // of 1184 over the lower floor of 1276)
    Entity scrab = MakeEntity(EntityKind::eScrab, 8000, 500, 300, 524, 319);
    world.mEntities.push_back(scrab);
    EXPECT_LT(::Bot::RecruitTask::AoHelloCellOff(g, world, mudNode, 8003, 340, 215, false), 0);
}

// The Scrabanian Temple's path 1, #8003 at 340,215 and #8007 at 390,214 on the ledge of 86..404 with the worker portal 8000 of 279..303,218:
// Abe can get up there, and a Mudokon on its portal's floor runs in by itself when that opens (Mudokon::FindBirdPortal), so the rescue is
// a chant alone from the floor below (out of the doves' reach), cheaper than the hello, follow and lead.
static NavInput PortalLedgeAbove()
{
    NavInput in;
    in.mIsAe = false;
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

TEST(BotAoSaves, AMudokonOnItsPortalsFloorIsRescuedByAChantAloneFromTheFloorBelow)
{
    NavGraph g;
    g.Build(PortalLedgeAbove());
    const World world = PortalLedgeWorld(false);
    const s32 abe = g.NodeAt(265, 215, false);
    ASSERT_GE(abe, 0) << g.Text();
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const Goap::Action* chant = nullptr;
    const Goap::Action* plain = nullptr;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.find("Rescue Mudokon#8003") != 0)
        {
            continue;
        }
        (a.mName.find(" by a chant from ") != std::string::npos ? chant : plain) = &a;
    }
    ASSERT_NE(chant, nullptr) << d.Text();
    ASSERT_NE(plain, nullptr);
    EXPECT_NE(chant->mName.find(",319"), std::string::npos) << chant->mName;
    EXPECT_LT(chant->mCost, plain->mCost);
}

// A Mudokon on its portal's floor that can be led from a cell out of the doves' reach is led, with no chant alone offered for it: the order of the saves is
// the plan's, and a chant alone first took it from the others (Rupture Farms' path 15: #16002 before #15016, the three left behind). Where the portal is
// by it on a ledge, as above, there is no such cell and the chant alone is.
TEST(BotAoSaves, AMudokonThatCanBeToldHelloOutOfTheDovesReachIsLedNotChantedForAlone)
{
    NavInput in = PortalLedgeAbove();
    in.mLines[0] = Line(86, 215, 700, 215, 0);
    NavGraph g;
    g.Build(in);
    World world = PortalLedgeWorld(false);
    world.mEntities[0].mLiveX = 520;
    world.mEntities[0].mX1 = 508;
    world.mEntities[0].mX2 = 532;
    const s32 abe = g.NodeAt(265, 215, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    s32 chants = 0;
    s32 plain = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.find("Rescue Mudokon#8003") == 0)
        {
            (a.mName.find(" by a chant from ") != std::string::npos ? chants : plain)++;
        }
    }
    EXPECT_EQ(chants, 0) << d.Text();
    EXPECT_GE(plain, 1) << d.Text();
}

// The chant is long, and a flying mine whose track goes over the nearest cell would come by him in it: the cell is one out of every
// mine's reach over its whole lap (the Scrabanian Temple's path 6: chanted for #10002 from 390,316 under the mines' lap and hit)
static s32 ChantCellX(bool withMine)
{
    NavInput in = PortalLedgeAbove();
    if (withMine)
    {
        in.mLines.push_back(Line(270, 285, 330, 285, 8));
        in.mLines.push_back(Line(330, 285, 330, 300, 8));
        in.mLines.push_back(Line(330, 300, 270, 300, 8));
        in.mLines.push_back(Line(270, 300, 270, 285, 8));
        NavFeature mine = Feature(FeatureKind::eFlyingMine, 258, 261, 282, 285);
        mine.mA = 35;
        mine.mB = 1024;
        mine.mC = 2048;
        in.mFeatures.push_back(mine);
    }
    NavGraph g;
    g.Build(in);
    const World world = PortalLedgeWorld(false);
    const s32 abe = g.NodeAt(265, 215, false);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    for (const Goap::Action& a : d.mActions)
    {
        const std::size_t at = a.mName.find("Rescue Mudokon#8003") == 0 ? a.mName.find(" by a chant from ") : std::string::npos;
        if (at != std::string::npos)
        {
            return std::stoi(a.mName.substr(at + 17));
        }
    }
    return -1;
}

TEST(BotAoSaves, AChantIsFromACellOutOfEveryFlyingMinesReachWhereThereIsOne)
{
    const s32 plain = ChantCellX(false);
    const s32 mined = ChantCellX(true);
    ASSERT_GE(plain, 0);
    ASSERT_GE(mined, 0);
    EXPECT_LT(std::abs(plain - 291), 40);
    // (the mine's track is 270..330, and he is 32 wide to a side)
    EXPECT_TRUE(mined <= 243 || mined >= 357) << mined;
}

TEST(BotRecruit, AHelloCellInReachOfAGonePortalsDovesIsNotUsed)
{
    NavGraph g;
    g.Build(PortalLedgeAbove());
    const s32 mud = g.NodeAt(390, 214, false);
    ASSERT_GE(mud, 0) << g.Text();
    World world = PortalLedgeWorld(false);
    world.mEntities.erase(world.mEntities.begin());
    // (340 is 61 off the portal's left edge of 279: its doves fly off at a word there, the portal there or gone)
    EXPECT_EQ(::Bot::RecruitTask::AoHelloCell(g, world, mud, 8007, 390, 214, false, -1, 4), -1);
    world.mEntities.back().mGone = true;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloCell(g, world, mud, 8007, 390, 214, false, -1, 4), -1);
    world.mEntities.pop_back();
    EXPECT_GE(::Bot::RecruitTask::AoHelloCell(g, world, mud, 8007, 390, 214, false, -1, 4), 0);
}

TEST(BotRescue, AFollowerIsNotCalledDownOffItsPortalsFloor)
{
    NavGraph g;
    g.Build(PortalLedgeAbove());
    World world = PortalLedgeWorld(false);
    EXPECT_TRUE(Domain::AoMudOnItsPortalsFloor(g, world, 340, 215, false));
    EXPECT_TRUE(Domain::AoMudOnItsPortalsFloor(g, world, 390, 214, false));
    // (another floor than the portal's, or no worker portal: the call down stays)
    EXPECT_FALSE(Domain::AoMudOnItsPortalsFloor(g, world, 340, 319, false));
    world.mEntities.back().mRescuePortal = false;
    EXPECT_FALSE(Domain::AoMudOnItsPortalsFloor(g, world, 340, 215, false));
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

// A crossing from the screen of 1264 onto the edge cell 615 of the next: he sets off on 1264's screen, so the cell over the edge is where he
// stands before it, not an end of it. The Scrabanian Temple's path 1: at 615 the walk on to 590 and the walk back to 1264 were as near, and he
// went back over and over ("turned back 6 times between 615,319 and 1314,319").
TEST(BotGoTo, ACrossingOntoAScreensEdgeCellEndsThereNotBackAcrossTheEdgeHeCameFrom)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 319, 615, 319, 0));
    in.mLines.push_back(Line(1264, 319, 1639, 319, 0));
    NavGraph g;
    g.Build(in);
    const s32 target = g.NodeAt(615, 319, false);
    const s32 over = g.NodeAt(1264, 319, false);
    const s32 beside = g.NodeAt(590, 319, false);
    const s32 start = g.NodeAt(1314, 319, false);
    ASSERT_GE(target, 0) << g.Text();
    ASSERT_GE(over, 0);
    ASSERT_GE(beside, 0);
    ASSERT_GE(start, 0);
    ASSERT_TRUE(g.AtScreenEdge(target)) << g.Text();
    const std::vector<s32> regions(g.Nodes().size(), 0);
    // set off on the far screen: the cell itself or the one beside it, not the cell he comes from
    const std::function<bool(s32)> coming = GoToTask::CellGoal(g, target, &regions, start);
    EXPECT_TRUE(coming(target));
    EXPECT_TRUE(coming(beside));
    EXPECT_FALSE(coming(over));
    // set off on the target's own screen: as before, the cell over the edge is as good
    const std::function<bool(s32)> near = GoToTask::CellGoal(g, target, &regions, beside);
    EXPECT_TRUE(near(over));
    EXPECT_FALSE(near(target));
}

// The Rupture Farms' path 18: #1007 (on the portal's floor, runs in by itself) and #10022 (has to be led) at portal 1002. The chant alone for
// #1007 first took the portal's opening and left #10022: the lead is the cheaper plan, #1007 runs in at its chant.
TEST(BotAoSaves, AChantAloneIsDearerWhereAMudokonThatMustBeLedWaitsAtTheSamePortal)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    // (the ledge ends 100 beyond the Mudokon, the doves' reach 75 either side of the portal: no hello from out of it, so the chant alone is the way)
    in.mLines.push_back(Line(86, 215, 404, 215, 0));
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    in.mLines.push_back(Line(404, 215, 1700, 215, 0));
    NavGraph g;
    g.Build(in);
    const auto cheapest = [&](bool led)
    {
        World world;
        Entity a = MakeEntity(EntityKind::eMudokon, 1007, 328, 175, 352, 215);
        a.mLive = true;
        a.mLiveX = 340;
        a.mLiveY = 215;
        world.mEntities.push_back(a);
        // (#1008 beside it, nearer to the cell on its right: its hello is not said from there, and from the left the doves are in reach: the chant alone)
        Entity beside = MakeEntity(EntityKind::eMudokon, 1008, 378, 175, 402, 214);
        beside.mLive = true;
        beside.mLiveX = 390;
        beside.mLiveY = 214;
        world.mEntities.push_back(beside);
        if (led)
        {
            // (a screen and more along the floor: out of the reach of the portal, it has to be led)
            Entity b = MakeEntity(EntityKind::eMudokon, 10022, 1388, 175, 1412, 215);
            b.mLive = true;
            b.mLiveX = 1400;
            b.mLiveY = 215;
            world.mEntities.push_back(b);
        }
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 1002, 279, 178, 303, 218);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const Domain d = Domain::Build(g, world, g.NodeAt(265, 215, false), nullptr, false, true);
        s32 chant = 100000;
        for (const Goap::Action& act : d.mActions)
        {
            if (act.mName.find("Rescue Mudokon#1007") == 0 && act.mName.find(" by a chant from ") != std::string::npos && act.mName.find("dead first") == std::string::npos)
            {
                chant = std::min(chant, act.mCost);
            }
        }
        return chant;
    };
    EXPECT_LT(cheapest(false), 1000);
    EXPECT_GE(cheapest(true), 1000);
}

// The Scrabanian Temple's path 1: a follower on the floor of its own worker portal (it runs in by itself when that opens) is not called down
// off the end of its floor as he leads; one on a floor with no portal of its own is (GoToTask's call-down).
TEST(BotRescue, AFollowerIsNotCalledDownOffItsPortalsFloorAsHeLeads)
{
    const auto logs = [](bool portal)
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(450, 214, 610, 214, 0));
        in.mLines.push_back(Line(250, 317, 610, 317, 0));
        BotTestAccess::Set(bot, in, true, 300, 317);
        World& world = BotTestAccess::TheWorld(bot);
        Entity mud = MakeEntity(EntityKind::eMudokon, 8003, 475, 174, 499, 214);
        mud.mLive = true;
        mud.mLiveX = 487;
        mud.mLiveY = 214;
        mud.mFollowing = true;
        world.mEntities.push_back(mud);
        if (portal)
        {
            Entity p = MakeEntity(EntityKind::eBirdPortal, 8000, 540, 178, 564, 218);
            p.mRescuePortal = true;
            world.mEntities.push_back(p);
        }
        GoToTask task("lead", [](s32 n)
                      { return n == 0; });
        task.SetLeading(true);
        for (s32 i = 0; i < 3; i++)
        {
            task.Next(bot, "");
            BotTestAccess::Put(bot, 300, 317);
        }
        return bot.LogText().find("called down from") != std::string::npos;
    };
    EXPECT_TRUE(logs(false));
    EXPECT_FALSE(logs(true));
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

// AO: hurried (a Scrab after him), the way to his open bird portal is one move: the running jump from where he is, a few cells short of it,
// not a walk to a cell, a stop and a hop. Not unhurried, not in AE. The Scrabanian Temple's path 6, down onto the floor of 797 with the portal
// of 365 75 px on and the Scrab turning at 515.
TEST(BotGoTo, HurriedTheOpenPortalIsRunIntoAtAJumpFromWhereHeIs)
{
    const auto first = [](bool ae, bool hurry)
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = ae;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        in.mLines.push_back(Line(1100, 213, 1900, 213, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 270, 289, 294, 313);
        portal.mDir = 1;
        portal.mDestPath = -1;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 1200, 189, 1224, 213);
        out.mCamera = 1;
        in.mFeatures.push_back(out);
        NavGraph probe;
        probe.Build(in);
        BotTestAccess::Set(bot, in, true, probe.Nodes()[NodeNear(probe, 410, 313)].mX, 313);
        RockAt open;
        open.mX = 282;
        open.mY = 300;
        BotTestAccess::TheWorld(bot).mPortalsOpen.push_back(open);
        const NavGraph& nav = bot.Nav();
        const s32 to = NodeNear(nav, 1400, 213);
        GoToTask task("through the portal", [to](s32 n)
                      { return n == to; });
        task.SetHurry(hurry);
        return task.Next(bot, "");
    };
    const TaskStep with = first(false, true);
    ASSERT_EQ(with.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(with.mPrim.mKind, Prim::Kind::eRunJump) << with.mPrim.Text();
    for (const TaskStep& other : {first(false, false), first(true, true)})
    {
        ASSERT_EQ(other.mKind, TaskStep::Kind::ePrim);
        EXPECT_NE(other.mPrim.mKind, Prim::Kind::eRunJump) << other.mPrim.Text();
    }
}

// AO: down a hoist onto a floor a Scrab is on, with the way going on along it: the way on and run are held through the landing (3 frames
// into a run, against 15 stood). The Scrabanian Temple's path 6, the ledge of 1464,213 down onto the floor of 317 with the Scrab at 1589.
TEST(BotGoTo, ADropOntoAScrabsFloorIsLetGoOfIntoARun)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(1264, 213, 1464, 213, 0));
    in.mLines.push_back(Line(1264, 317, 1639, 317, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 1454, 224, 1478, 323));
    in.mFeatures.back().mDir = 0;
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(1464, 213, false);
    const s32 land = g.NodeAt(1464, 317, false);
    const s32 beyond = g.NodeAt(1439, 317, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(land, 0);
    ASSERT_GE(beyond, 0);
    const NavEdge* down = FindEdge(g, top, land, EdgeKind::eHoistDown);
    const NavEdge* on = FindEdge(g, land, beyond, EdgeKind::eWalk);
    ASSERT_NE(down, nullptr) << g.Text();
    ASSERT_NE(on, nullptr) << g.Text();
    const std::vector<s32> path{static_cast<s32>(down - g.Edges().data()), static_cast<s32>(on - g.Edges().data())};
    World world;
    EXPECT_EQ(BotTestAccess::LandRunAfterOf(g, world, path), 0u);
    ScrabAt scrab;
    scrab.mX = 1589;
    scrab.mY = 317;
    world.mScrabs.push_back(scrab);
    EXPECT_EQ(BotTestAccess::LandRunAfterOf(g, world, path), static_cast<u32>(Btn::eLeft | Btn::eRun));
    world.mScrabs[0].mY = 213;
    EXPECT_EQ(BotTestAccess::LandRunAfterOf(g, world, path), 0u);
}

// AO: the go for the race along the floor of several screens, from where the Scrab is (Stock Yards 6, the stint's own runs: sy6h/g3_*). The landing
// is at 1489, 23 frames after the go (the stint's first place at 16, and 7 of the drop); the Scrab walks left at 2.2 px a frame, its beat ends at 1314.
TEST(BotScrab, TheRaceGoesWhenTheScrabHasWalkedPastTheLandingAwayFromItAndIsAGoodWayFromTheEndOfItsBeat)
{
    s32 gap = 0;
    // the go that won: at 1514 walking left, it is at 1464 as he lands
    EXPECT_TRUE(ScrabWaryTask::RaceGo(1514, true, true, true, 1314, 1489, 23, &gap));
    EXPECT_GE(gap, 20);
    // 15 frames sooner: at 1555, it comes by the landing as he does
    EXPECT_FALSE(ScrabWaryTask::RaceGo(1555, true, true, true, 1314, 1489, 23, &gap));
    EXPECT_LT(gap, 20);
    // at the wall, turning to run back at him
    EXPECT_FALSE(ScrabWaryTask::RaceGo(1314, true, true, true, 1314, 1489, 23, &gap));
    // standing: it sees him as he lands
    EXPECT_FALSE(ScrabWaryTask::RaceGo(1514, true, true, false, 1314, 1489, 23, &gap));
    // walking the way he runs, behind or ahead of the landing, he is run past or at: no go
    EXPECT_FALSE(ScrabWaryTask::RaceGo(1460, false, true, true, 1639, 1489, 23, &gap));
    // walking toward the landing is no go either
    EXPECT_FALSE(ScrabWaryTask::RaceGo(1400, false, true, true, 1639, 1489, 23, &gap));
    // and mirrored: the landing at 5585, the Scrab at 5600 walking right away from it, its beat to 5791
    EXPECT_TRUE(ScrabWaryTask::RaceGo(5600, false, false, true, 5791, 5535, 23, &gap));
}

// The race decides only on a floor longer than a screen with the Scrab seen on his screen at the decision
TEST(BotScrab, TheRaceDecidesOnlyOnAFloorOfSeveralScreensWithTheScrabSeen)
{
    EXPECT_TRUE(ScrabWaryTask::UsesChase(4, 300, true));
    EXPECT_FALSE(ScrabWaryTask::UsesChase(4, 300, false));
    EXPECT_FALSE(ScrabWaryTask::UsesChase(1, 300, true));
    EXPECT_TRUE(ScrabWaryTask::UsesChase(2, 300, true));
    EXPECT_FALSE(ScrabWaryTask::UsesChase(4, 100, true));
}

// AO: a chant opens a bird portal only while its doves are there (an idle portal seen) and he is out of their reach; gone, he would stand chanting for ever
TEST(BotScrab, AChantIsNotTriedAtAPortalWhoseDovesAreGone)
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
    abe.mX = 250;
    abe.mY = 100;
    World world;
    EXPECT_FALSE(ScrabWaryTask::ChantOpens(world, g, portal, abe, false));
    RockAt idle;
    idle.mX = 410;
    idle.mY = 100;
    world.mAoPortalsIdle.push_back(idle);
    EXPECT_TRUE(ScrabWaryTask::ChantOpens(world, g, portal, abe, false));
    abe.mX = 380;
    EXPECT_FALSE(ScrabWaryTask::ChantOpens(world, g, portal, abe, false));
}

// AO: the word to the Mudokon that is to follow is begun by the race's clock: when the go is not more than 70 frames off, and not before (the early word, 370 frames
// before the go, was forgotten: it stands idle 150 frames at most)
TEST(BotScrab, TheWordIsBegunWhenTheRaceGoesInLessThanSeventyFramesNotBefore)
{
    // at 1514 walking left the go is now
    EXPECT_EQ(ScrabWaryTask::FramesToGo(1514, true, true, true, 1314, 1489, 23, ScrabWaryTask::kWordLead), 0);
    // at 1555 (the go that came too soon) it is a good way on: 17 frames
    const s32 soon = ScrabWaryTask::FramesToGo(1555, true, true, true, 1314, 1489, 23, ScrabWaryTask::kWordLead);
    EXPECT_GT(soon, 10);
    EXPECT_LT(soon, 30);
    // at 1800 it is far off: more than 70 frames
    EXPECT_EQ(ScrabWaryTask::FramesToGo(1800, true, true, true, 1314, 1489, 23, ScrabWaryTask::kWordLead), -1);
    // standing, or walking the other way: no
    EXPECT_EQ(ScrabWaryTask::FramesToGo(1555, true, true, false, 1314, 1489, 23, ScrabWaryTask::kWordLead), -1);
    EXPECT_EQ(ScrabWaryTask::FramesToGo(1555, false, true, true, 1639, 1489, 23, ScrabWaryTask::kWordLead), -1);
}

// AO: down off a ledge by a hop (not a hoist) onto a floor a Scrab is on, with the way going on along it: the run is held through the landing too.
// Stock Yards 6's ledge of 1389,1177, hopped down to 1489,1276 with the Scrab at 1514 (sy6h/k2.trace: stood 13 frames in m98 and the Scrab had him).
TEST(BotGoTo, ADropByAHopOntoAScrabsFloorIsLetGoOfIntoARun)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(1264, 1177, 1389, 1177, 0));
    in.mLines.push_back(Line(1264, 1276, 1639, 1276, 0));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(1389, 1177, false);
    const s32 land = g.NodeAt(1489, 1276, false);
    const s32 beyond = g.NodeAt(1514, 1276, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(land, 0);
    ASSERT_GE(beyond, 0);
    const NavEdge* down = FindEdge(g, top, land, EdgeKind::eHop);
    const NavEdge* on = FindEdge(g, land, beyond, EdgeKind::eWalk);
    if (!down)
    {
        // (whichever the edge off that ledge is that lands there: a fall)
        down = FindEdge(g, top, land, EdgeKind::eFall);
    }
    ASSERT_NE(on, nullptr) << g.Text();
    if (down && down->mKind == EdgeKind::eHop)
    {
        const std::vector<s32> path{static_cast<s32>(down - g.Edges().data()), static_cast<s32>(on - g.Edges().data())};
        World world;
        EXPECT_EQ(BotTestAccess::LandRunAfterOf(g, world, path), 0u);
        ScrabAt scrab;
        scrab.mX = 1514;
        scrab.mY = 1276;
        world.mScrabs.push_back(scrab);
        EXPECT_EQ(BotTestAccess::LandRunAfterOf(g, world, path), static_cast<u32>(Btn::eRight | Btn::eRun));
        // (a Scrab at the far end of the floor, 211 px off: the landing is stood in as before. The Scrabanian Temple's path 9.)
        world.mScrabs[0].mX = 1700;
        EXPECT_EQ(BotTestAccess::LandRunAfterOf(g, world, path), 0u);
        EXPECT_TRUE(GoToTask::HoldsRunThroughLanding(EdgeKind::eHop, GoToTask::kLandRunReach));
        EXPECT_FALSE(GoToTask::HoldsRunThroughLanding(EdgeKind::eHop, GoToTask::kLandRunReach + 1));
        EXPECT_EQ(GoToTask::kLandRunReach, 165);
        EXPECT_TRUE(GoToTask::HoldsRunThroughLanding(EdgeKind::eHoistDown, 400));
    }
    else
    {
        ADD_FAILURE() << "no hop edge off the ledge: " << g.Text();
    }
}

// AO: the lure is offered when the stint is along a floor of several screens, a Scrab of it is known but not seen, and he stands on a ledge to come back to; not
// when it is seen already, not on a short floor, not without a ledge, and not again once begun (Stock Yards 6's lower floor, Scrab#8000 loaded only on its own camera)
TEST(BotScrab, TheLureIsOfferedForAnUnseenScrabOnALongFloorFromALedgeOnlyOnce)
{
    EXPECT_TRUE(ScrabWaryTask::WantsLure(4, 300, false, true, true, 0));
    EXPECT_FALSE(ScrabWaryTask::WantsLure(4, 300, true, true, true, 0));
    EXPECT_FALSE(ScrabWaryTask::WantsLure(1, 300, false, true, true, 0));
    EXPECT_FALSE(ScrabWaryTask::WantsLure(4, 100, false, true, true, 0));
    EXPECT_FALSE(ScrabWaryTask::WantsLure(4, 300, false, false, true, 0));
    EXPECT_FALSE(ScrabWaryTask::WantsLure(4, 300, false, true, false, 0));
    EXPECT_FALSE(ScrabWaryTask::WantsLure(4, 300, false, true, true, 1));
}

// AO: a stint to a cell on the Scrab's floor, come onto it from off it, stays on it to the cell: a running jump off it to a ledge and a hop back down
// is cheaper by the time on it, but is a stint of its own again, a wait for the Scrab again. Stock Yards 6's lower floor, from the east ledge to the
// open portal at the west end: the way went up to the west ledge at 1389,1177 and down again.
TEST(BotScrab, AStintToACellOnTheScrabsFloorStaysOnItAndDoesNotLeaveForALedge)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1264, 1177, 1389, 1177, 0));
    in.mLines.push_back(Line(1264, 1276, 1639, 1276, 0));
    in.mLines.push_back(Line(2288, 1177, 2413, 1177, 0));
    in.mLines.push_back(Line(2288, 1276, 2663, 1276, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 1379, 1188, 1403, 1282));
    in.mFeatures.back().mDir = 0;
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 2413, 1177);
    const NavGraph& nav = bot.Nav();
    const s32 start = nav.NodeAt(2413, 1177, false);
    const s32 target = nav.NodeAt(1439, 1276, false);
    ASSERT_GE(start, 0) << nav.Text();
    ASSERT_GE(target, 0) << nav.Text();
    // (the lower floor is the Scrab's, he comes onto it from the ledge east of it)
    std::vector<char> hot(nav.Nodes().size(), 0);
    for (std::size_t i = 0; i < hot.size(); i++)
    {
        hot[i] = nav.Nodes()[i].mY == 1276;
    }
    bool offTheFloor = false;
    const std::vector<s32> way = BotTestAccess::StintPathOf(bot, start, target, hot);
    ASSERT_FALSE(way.empty()) << nav.Text();
    for (const s32 e : way)
    {
        offTheFloor = offTheFloor || (hot[static_cast<std::size_t>(nav.Edges()[static_cast<std::size_t>(e)].mFrom)] && !hot[static_cast<std::size_t>(nav.Edges()[static_cast<std::size_t>(e)].mTo)]);
    }
    EXPECT_FALSE(offTheFloor) << nav.Text();
    EXPECT_TRUE(ScrabWaryTask::LeavesTheFloorOfATarget(true, true, false, false));
    EXPECT_FALSE(ScrabWaryTask::LeavesTheFloorOfATarget(true, true, false, true));
    // (a way that ends in a portal on the floor is one that ends on it: the portal's far side is another screen)
    EXPECT_TRUE(ScrabWaryTask::StaysOnTheFloor(false, false, true));
    EXPECT_TRUE(ScrabWaryTask::StaysOnTheFloor(false, true, false));
    EXPECT_FALSE(ScrabWaryTask::StaysOnTheFloor(false, false, false));
    EXPECT_FALSE(ScrabWaryTask::StaysOnTheFloor(true, true, true));
    EXPECT_FALSE(ScrabWaryTask::LeavesTheFloorOfATarget(false, true, false, false));
}

// AO: only a Scrab walking its beat (the World's motion 102, or 110 the stand into the walk) is one the race is timed by: a standing one (0) walks on
// nowhere, one that howls (26) has seen him, a runner (103) is after him already. Stock Yards 6's east ledge, the Scrab at 5585 howling, taken for a
// walker 35 px past the landing: Abe dropped onto it, 3 times.
TEST(BotScrab, OnlyAScrabWalkingItsBeatIsOneTheRaceIsTimedBy)
{
    EXPECT_TRUE(ScrabWaryTask::Patrols(102));
    EXPECT_TRUE(ScrabWaryTask::Patrols(110));
    EXPECT_FALSE(ScrabWaryTask::Patrols(0));
    EXPECT_FALSE(ScrabWaryTask::Patrols(26));
    EXPECT_FALSE(ScrabWaryTask::Patrols(103));
}

// AO: a long fall, 300..420 down, carries him on in the air by the roll's speed: the hoist he is to catch is where that puts him, 143 out for 374 down.
// The Scrabanian Temple's path 6, off the stub at 583,319 to the hoist at 429..453,693. A hoist a few cells out, as the shorter falls reach, is not one
// he is carried past; and a fall of over 420 reaches none.
TEST(BotNav, ALongFallIsCaughtByTheHoistTheRollsSpeedCarriesHimTo)
{
    const auto caught = [](s32 hoistX1, s32 hoistX2, s32 hoistY, std::string* text = nullptr)
    {
        NavInput in;
        in.mIsAe = false;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(583, 319, 700, 319, 0));
        in.mLines.push_back(Line(300, hoistY, 520, hoistY, 0));
        // (a ceiling over the stub: he is let off its left end rolling)
        in.mLines.push_back(Line(580, 290, 700, 290, 3));
        NavFeature hoist = Feature(FeatureKind::eHoist, hoistX1, hoistY, hoistX2, hoistY + 30);
        hoist.mDir = 2;
        in.mFeatures = {hoist};
        NavGraph g;
        g.Build(in);
        if (text)
        {
            *text = g.Text();
        }
        s32 count = 0;
        for (const NavEdge& e : g.Edges())
        {
            count += e.mKind == EdgeKind::eFall && e.mHung && g.Nodes()[e.mFrom].mY == 319 && g.Nodes()[e.mTo].mY == hoistY && g.Nodes()[e.mFrom].mX <= 620 ? 1 : 0;
        }
        return count;
    };
    // 374 down, the hoist 143 out
    std::string dump;
    EXPECT_GE(caught(429, 453, 693, &dump), 1) << dump;
    // 374 down, a hoist a cell or two out: carried past it
    EXPECT_EQ(caught(540, 565, 693), 0);
    // 440 down: no long fall
    EXPECT_EQ(caught(429, 453, 759), 0);
}

// AO: down a hoist onto a Scrab's floor with the bird portal a few cells along it the way goes into: the run is held through the landing toward the
// portal as it is toward a cell on (the portal's edge starts at the landing's own cell, its middle further on). The Scrabanian Temple's path 6.
TEST(BotGoTo, ADropOntoAScrabsFloorIsLetGoOfIntoARunTowardAPortalOnIt)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(100, 213, 300, 213, 0));
    in.mLines.push_back(Line(100, 317, 475, 317, 0));
    in.mLines.push_back(Line(1100, 213, 1300, 213, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 290, 224, 314, 323));
    in.mFeatures.back().mDir = 0;
    NavFeature portal = Feature(FeatureKind::ePortal, 216, 293, 240, 317);
    portal.mDir = 1;
    portal.mDestPath = -1;
    portal.mDestCamera = 1;
    in.mFeatures.push_back(portal);
    NavFeature out = Feature(FeatureKind::ePortalExit, 1200, 189, 1224, 213);
    out.mCamera = 1;
    in.mFeatures.push_back(out);
    ::Bot::Bot bot;
    NavGraph probe;
    probe.Build(in);
    BotTestAccess::Set(bot, in, true, probe.Nodes()[NodeNear(probe, 300, 213)].mX, 213);
    RockAt open;
    open.mX = 228;
    open.mY = 300;
    BotTestAccess::TheWorld(bot).mPortalsOpen.push_back(open);
    const NavGraph& g = bot.Nav();
    const s32 top = g.NodeAt(300, 213, false);
    const s32 land = g.NodeAt(300, 317, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(land, 0);
    const NavEdge* down = FindEdge(g, top, land, EdgeKind::eHoistDown);
    ASSERT_NE(down, nullptr) << g.Text();
    const NavNode& l = g.Nodes()[static_cast<std::size_t>(land)];
    const NavEdge* in_portal = nullptr;
    for (s32 k = l.mFirstEdge; k < l.mFirstEdge + l.mEdgeCount; k++)
    {
        in_portal = g.Edges()[static_cast<std::size_t>(k)].mKind == EdgeKind::ePortal ? &g.Edges()[static_cast<std::size_t>(k)] : in_portal;
    }
    ASSERT_NE(in_portal, nullptr) << g.Text();
    const std::vector<s32> path{static_cast<s32>(down - g.Edges().data()), static_cast<s32>(in_portal - g.Edges().data())};
    World world;
    EXPECT_EQ(BotTestAccess::LandRunAfterOf(g, world, path), 0u);
    ScrabAt scrab;
    scrab.mX = 425;
    scrab.mY = 317;
    world.mScrabs.push_back(scrab);
    EXPECT_EQ(BotTestAccess::LandRunAfterOf(g, world, path), static_cast<u32>(Btn::eLeft | Btn::eRun)) << g.Text();
}

// AO: with a bird portal on his screen not yet open, and the Scrab's moment possibly there now, he chants it open only once he is settled: just landed or
// still on his feet from the last step he waits a frame (the go is not taken before the chant). The Scrabanian Temple's path 6, the exit portal.
TEST(BotScrab, TheBirdPortalIsChantedOpenFirstFromAStandAndAWaitedForWhileHeIsMoving)
{
    const auto step = [](bool settled, TaskStep* out, bool* got)
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(0, 313, 900, 313, 0));
        in.mLines.push_back(Line(1100, 213, 1900, 213, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 270, 289, 294, 313);
        portal.mDir = 1;
        portal.mDestPath = -1;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out2 = Feature(FeatureKind::ePortalExit, 1200, 189, 1224, 213);
        out2.mCamera = 1;
        in.mFeatures.push_back(out2);
        NavGraph probe;
        probe.Build(in);
        BotTestAccess::Set(bot, in, true, probe.Nodes()[NodeNear(probe, 410, 313)].mX, 313);
        RockAt idle;
        idle.mX = 282;
        idle.mY = 313;
        BotTestAccess::TheWorld(bot).mAoPortalsIdle.push_back(idle);
        if (!settled)
        {
            BotTestAccess::Busy(bot);
        }
        ScrabWaryTask task("through the portal", NodeNear(bot.Nav(), 1400, 213), 0, 0);
        const std::vector<char> hot(bot.Nav().Nodes().size(), 1);
        *got = BotTestAccess::OpenPortalStepOf(task, bot, hot, *out);
    };
    TaskStep chant;
    bool got = false;
    step(true, &chant, &got);
    ASSERT_TRUE(got);
    ASSERT_EQ(chant.mKind, TaskStep::Kind::ePrim);
    EXPECT_NE(chant.mPrim.mBits & Btn::eChant, 0u) << chant.mPrim.Text();
    TaskStep wait;
    step(false, &wait, &got);
    ASSERT_TRUE(got);
    ASSERT_EQ(wait.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(wait.mPrim.mBits & Btn::eChant, 0u) << wait.mPrim.Text();
}

// AO: the climb up the hoists is timed with the way he faces on the ledge: the mine's box is met on the side he hangs on, so one mine track clears for one
// facing and not the other. The Scrabanian Temple's path 6, the chain of 3562,1174 up to 3562,795.
TEST(BotGoTo, TheClimbsTimingFollowsTheWayHeFacesOnTheLedge)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
    in.mLines.push_back(Line(3142, 795, 3571, 795, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1174, 3577, 1270));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3546, 795, 3572, 1170));
    NavGraph g;
    g.Build(in);
    const s32 foot = g.NodeAt(3562, 1174, false);
    const s32 top = g.NodeAt(3562, 795, false);
    ASSERT_GE(foot, 0);
    ASSERT_GE(top, 0);
    const NavEdge* up = FindEdge(g, foot, top, EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    const s32 edge = static_cast<s32>(up - g.Edges().data());
    bool differs = false;
    for (s32 d = -200; d <= 200 && !differs; d++)
    {
        TestMine mine;
        mine.mXs = {3440 + d, 3500 + d, 3500 + d, 3440 + d, 3440 + d};
        mine.mYs = {1160, 1160, 1168, 1168, 1160};
        mine.mPace = 3.5;
        u32 frame = 0;
        const BombCycle cycle = Watched(mine, frame);
        differs = (GoToTask::ChainGap(g, cycle, foot, edge, true, 1) >= 0) != (GoToTask::ChainGap(g, cycle, foot, edge, false, 1) >= 0);
    }
    EXPECT_TRUE(differs);
}

// AO: the word and the go of a floor that is not a short beat (t6x) are the Scrabanian Temple's path 6's: stints under 100 frames (46, 84, 48 there), or a best
// moment that leaves less than twice the frames on the floor (278 of 329). The path 8's long floor to the bells (120 frames, best 612 or -75) waits for the spare.
TEST(BotScrab, TheLongFloorsWordAndGoAreTheTemple6sForShortStintsAndTheTemple8sWaitOtherwise)
{
    EXPECT_TRUE(ScrabWaryTask::LongFloorGo(false, 46, 18));
    EXPECT_TRUE(ScrabWaryTask::LongFloorGo(false, 84, -1000));
    EXPECT_TRUE(ScrabWaryTask::LongFloorGo(false, 48, 964));
    EXPECT_TRUE(ScrabWaryTask::LongFloorGo(false, 329, 278));
    EXPECT_FALSE(ScrabWaryTask::LongFloorGo(false, 120, -75));
    EXPECT_FALSE(ScrabWaryTask::LongFloorGo(false, 120, 612));
    // a short beat is tp8's own
    EXPECT_FALSE(ScrabWaryTask::LongFloorGo(true, 46, 18));
}

// SY1: stood on a Slig's floor by a gap, the Slig about to see him, a hop over the gap that catches the far ledge is a way out of its
// line if it does not see him before he hangs there (BeatWayTask::HangOffEdge). The Stock Yards' path 1, Secret B: at 4536,1278 on
// the beat of the Slig of the floor of 1276, shot as it came back, every try: "hang from the pit's edges while the Sligs pass".
TEST(BotBeatWay, AHopThatCatchesTheFarLedgeHidesHimFromASligComingBack)
{
    // (screens 368 wide: the pit and its ledges on one, the far end of the Slig's floor on the next)
    NavInput in = AoSligPit();
    in.mCamW = 368;
    NavGraph g;
    g.Build(in);
    const s32 ledge = g.NodeAt(2513, 800, false);
    const s32 near = g.NodeAt(2413, 800, false);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(near, 0);
    ASSERT_NE(g.CameraOf(2513, 795), g.CameraOf(2740, 795));
    World world;
    // Coming back along its floor from the next screen: the hop back over the pit, hung below 2413 before it is on his
    SligAt slig = GuardAt(2740, 800, true, 2);
    slig.mSeen = true;
    slig.mBeatMin = 2550;
    slig.mBeatMax = 2743;
    world.mSligs.push_back(slig);
    const s32 off = BeatWayTask::HangOffEdge(g, world, false, ledge, near, false, nullptr);
    ASSERT_GE(off, 0);
    EXPECT_EQ(g.Edges()[off].mTo, near);
    EXPECT_EQ(g.Edges()[off].mKind, EdgeKind::eHop);
    EXPECT_TRUE(GoToTask::CatchesLedge(g, g.Edges()[off]));
    // On his screen already, facing him: seen on the hop, none
    world.mSligs[0].mX = 2560;
    EXPECT_LT(BeatWayTask::HangOffEdge(g, world, false, ledge, near, false, nullptr), 0);
    // (and none in AE)
    in.mIsAe = true;
    NavGraph ae;
    ae.Build(in);
    world.mSligs[0].mX = 2740;
    EXPECT_LT(BeatWayTask::HangOffEdge(ae, world, false, ae.NodeAt(2513, 800, false), ae.NodeAt(2413, 800, false), false, nullptr), 0);
}

// SY1/SY2: a hop over a gap to hang from its far ledge, out of a Slig's line, is only toward the way on: back the way he came he was up
// again on the floor he left in the same Slig's way, and over and back for good (the Stock Yards' path 1 at 4436/4536, path 2 at
// 2413/2513, a hundred hops a try)
TEST(BotBeatWay, AHopToHangFromAFarLedgeIsOnlyTowardTheWayOn)
{
    NavInput in = AoSligPit();
    in.mCamW = 368;
    NavGraph g;
    g.Build(in);
    const s32 ledge = g.NodeAt(2513, 800, false);
    const s32 near = g.NodeAt(2413, 800, false);
    const s32 on = g.NodeAt(2663, 800, false);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(near, 0);
    ASSERT_GE(on, 0);
    World world;
    SligAt slig = GuardAt(2740, 800, true, 2);
    slig.mSeen = true;
    slig.mBeatMin = 2550;
    slig.mBeatMax = 2743;
    world.mSligs.push_back(slig);
    // The way on is back over the pit: the hop
    EXPECT_GE(BeatWayTask::HangOffEdge(g, world, false, ledge, near, false, nullptr), 0);
    // The way on is along the Slig's floor: not back over it
    EXPECT_LT(BeatWayTask::HangOffEdge(g, world, false, ledge, on, false, nullptr), 0);
}

// SY1: a stretch past the Sligs' beats may end in a hop that catches the far ledge of a gap: hung there he is out of their line
// (BeatWayTask::HungEnd), so he goes on after a Slig and hangs as it turns at the end of its beat. The Stock Yards' path 1, Secret B:
// behind Slig#8007 along 4536..5535 and over the pit to hang from 5635.
TEST(BotBeatWay, AStretchEndingInAHopThatCatchesALedgeEndsHungOutOfSight)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 near = g.NodeAt(2413, 800, false);
    const s32 ledge = g.NodeAt(2513, 800, false);
    const s32 on = g.NodeAt(2538, 800, false);
    ASSERT_GE(near, 0);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(on, 0);
    const NavEdge* hop = FindEdge(g, near, ledge, EdgeKind::eHop);
    const NavEdge* walk = FindEdge(g, ledge, on, EdgeKind::eWalk);
    ASSERT_NE(hop, nullptr);
    ASSERT_NE(walk, nullptr);
    const s32 hopIdx = static_cast<s32>(hop - g.Edges().data());
    const s32 walkIdx = static_cast<s32>(walk - g.Edges().data());
    const std::vector<s32> over{hopIdx};
    EXPECT_TRUE(BeatWayTask::HungEnd(g, over, 1));
    const auto hung = BeatWayTask::LegPoses(g, over, 1, false);
    ASSERT_FALSE(hung.empty());
    EXPECT_TRUE(hung.back().mHidden);
    // (on along the floor after it: he is up and on, in the open)
    const std::vector<s32> overAndOn{hopIdx, walkIdx};
    EXPECT_FALSE(BeatWayTask::HungEnd(g, overAndOn, 2));
    EXPECT_FALSE(BeatWayTask::LegPoses(g, overAndOn, 2, false).back().mHidden);
}


// SY1: two floors a pit by a landing, a Slig on each walking beats that go over two screens. The lower floor's far rim (a hop over the
// pit catches it, hung there) is a place to take the top Slig over from even with the lower Slig awake on that screen, while that
// Slig's beat leaves the screen: it is waited for hung (DomainStep::mWindow), not wanted dead first. With the lower Slig's beat
// inside the screen it is as before: dead first. The Stock Yards' path 1, Secret B: Slig#8006 over 4486..5609 on the floor of 1174
// and Slig#8007 over 4561..5509 on the floor of 1278, "hang from the pit's edges while the Sligs pass".
struct RimTakeOver
{
    bool mFound = false;
    bool mWindow = false;
    bool mWantsLowerDead = false;
    s32 mX = 0;
};

static RimTakeOver RimTakeOverOf(s32 lowerBeatMax, bool ae)
{
    NavInput in;
    in.mIsAe = ae;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(4336, 1278, 4450, 1278, 0));
    in.mLines.push_back(Line(4526, 1278, 5000, 1278, 0));
    in.mLines.push_back(Line(5181, 1278, 5535, 1278, 0));
    in.mLines.push_back(Line(4336, 1174, 5000, 1174, 0));
    in.mLines.push_back(Line(5181, 1174, 5635, 1174, 0));
    NavFeature left = Feature(FeatureKind::eEdge, 4426, 1279, 4450, 1303);
    left.mA = 1;
    left.mDir = 0;
    in.mFeatures.push_back(left);
    NavFeature right = Feature(FeatureKind::eEdge, 4526, 1279, 4550, 1303);
    right.mA = 1;
    right.mDir = 1;
    in.mFeatures.push_back(right);
    NavGraph g;
    g.Build(in);
    World world;
    Entity top = MakeEntity(EntityKind::eSlig, 8006, 4498, 1134, 4522, 1174);
    top.mBeatMin = 4100;
    top.mBeatMax = lowerBeatMax > 5000 ? 5100 : 4486;
    world.mEntities.push_back(top);
    Entity low = MakeEntity(EntityKind::eSlig, 8007, 4698, 1238, 4722, 1278);
    low.mBeatMin = lowerBeatMax > 5000 ? 5000 : 4561;
    low.mBeatMax = lowerBeatMax;
    world.mEntities.push_back(low);
    // (the Sligs as seen: the beats' pauses and where they walk)
    SligAt topAt = GuardAt(4600, 1174, false, 2);
    topAt.mId = 8006;
    topAt.mSeen = true;
    topAt.mBeatMin = top.mBeatMin;
    topAt.mBeatMax = top.mBeatMax;
    SligAt lowAt = GuardAt(4700, 1278, true, 2);
    lowAt.mId = 8007;
    lowAt.mSeen = true;
    lowAt.mBeatMin = low.mBeatMin;
    lowAt.mBeatMax = low.mBeatMax;
    world.mSligs.push_back(topAt);
    world.mSligs.push_back(lowAt);
    const s32 abe = g.NodeAt(4386, 1278, false);
    RimTakeOver out;
    if (abe < 0)
    {
        return out;
    }
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const std::string prefix = "Take over Slig#8006 and burst it from ";
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind(prefix, 0) != 0)
        {
            continue;
        }
        const DomainStep& step = d.mSteps[static_cast<std::size_t>(a.mTag)];
        if (step.mKind != StepKind::eBurstSlig)
        {
            continue;
        }
        out.mFound = true;
        out.mWindow = step.mWindow;
        out.mX = std::atoi(a.mName.c_str() + prefix.size());
        for (const Goap::Fact& f : a.mPre)
        {
            out.mWantsLowerDead = out.mWantsLowerDead || (f == Goap::Fact{Key::Mud(8007), 2});
        }
    }
    return out;
}

TEST(BotBeats, AHangsRimIsATakeOverStandWhenTheLevelSligsBeatLeavesTheScreen)
{
    const RimTakeOver far = RimTakeOverOf(5600, false);
    ASSERT_TRUE(far.mFound);
    EXPECT_TRUE(far.mWindow);
    EXPECT_FALSE(far.mWantsLowerDead);
    // (the Sligs' beats as the Stock Yards' path 1 has them promise no overlap: no window stand, the other Slig dead first)
    // (the lower Slig's beat inside the screen: always in sight of the rim, dead first, no window)
    const RimTakeOver near = RimTakeOverOf(4700, false);
    if (near.mFound)
    {
        EXPECT_FALSE(near.mWindow);
        EXPECT_TRUE(near.mWantsLowerDead);
    }
    // (AE: none of it)
    const RimTakeOver ae = RimTakeOverOf(5600, true);
    EXPECT_FALSE(ae.mWindow);
}

// SY1: a bird portal's crossing is done where it lets him out, and where the plan's next crossing starts on that floor, from a cell of
// it or from which another edge (not a walk) goes where it goes, at that cell: the walk to the landing cell and on is time stood in
// the open. The Stock Yards' path 1, Secret B: out at 4436,1278 for 4386 (the next crossing the running jump from 4386 to 4536, the
// hop from 4436 there too) with the Slig of 4711 facing him, shot as he walked back.
TEST(BotAoSligHang, APortalsLandingIsGoneOnWhereTheNextCrossingStartsOnThatFloor)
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

// (before a walk the old goal: only the landing cell, as PortalLandingGoal only ends a crossing early before a jump; it moved Paramonian
// Temple 2's done cell 46 frames sooner)
TEST(BotGoTo, PortalLandingGoalUnchangedBeforeAWalk)
{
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
    NavGraph g;
    g.Build(in);
    const s32 land = g.NodeAt(662, 460, false);
    ASSERT_GE(land, 0);
    s32 edge = -1;
    s32 walk = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Edges().size()); i++)
    {
        const NavEdge& e = g.Edges()[i];
        edge = e.mKind == EdgeKind::ePortal && e.mTo == land ? i : edge;
        walk = e.mKind == EdgeKind::eWalk && e.mFrom == g.NodeAt(687, 460, false) ? i : walk;
    }
    ASSERT_GE(edge, 0) << g.Text();
    ASSERT_GE(walk, 0);
    const std::function<bool(s32)> goal = GoToTask::PortalLandingGoal(g, edge, walk, [land](s32 n)
                                                                      { return n == land; });
    EXPECT_TRUE(goal(land));
    EXPECT_FALSE(goal(g.NodeAt(687, 460, false)));
}

// SY1: a take-over from a hung rim is begun in a window: by the Sligs' tracks the one to take over stays on his screen for the pull up
// and the chant, and none of the Sligs level with the rim is on it before it is done (BeatWayTask::WindowOpen).
TEST(BotBeats, TheTakeOverWindowIsOpenWhileTheTargetIsOnTheScreenAndTheLevelSligIsOff)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(4336, 1278, 4450, 1278, 0));
    in.mLines.push_back(Line(4526, 1278, 5000, 1278, 0));
    in.mLines.push_back(Line(5000, 1278, 5535, 1278, 0));
    in.mLines.push_back(Line(4336, 1174, 5000, 1174, 0));
    in.mLines.push_back(Line(5000, 1174, 5635, 1174, 0));
    NavGraph g;
    g.Build(in);
    const s32 cam = g.CameraOf(4536, 1272);
    ASSERT_NE(cam, g.CameraOf(5400, 1272));
    const auto world = [](s32 topX, s32 lowX)
    {
        World w;
        SligAt top = GuardAt(topX, 1174, false, 2);
        top.mId = 8006;
        top.mSeen = true;
        top.mBeatMin = 4486;
        top.mBeatMax = 5609;
        SligAt low = GuardAt(lowX, 1278, false, 2);
        low.mId = 8007;
        low.mSeen = true;
        low.mBeatMin = 4561;
        low.mBeatMax = 5509;
        w.mSligs.push_back(top);
        w.mSligs.push_back(low);
        return w;
    };
    const std::vector<u32> level{8007};
    // (the top one on the screen walking right, the lower one far off at the end of its beat, walking away: open for a short need)
    EXPECT_TRUE(BeatWayTask::WindowOpen(g, world(4600, 5500).mSligs, cam, 8006, level, 20));
    // (not for the length of the whole beat: the top one is off the screen long before the end)
    EXPECT_FALSE(BeatWayTask::WindowOpen(g, world(4600, 5500).mSligs, cam, 8006, level, 400));
    // (but it may be off the screen early, if it is back on it for the last frames the chant takes it in)
    EXPECT_TRUE(BeatWayTask::WindowOpen(g, world(4300, 5500).mSligs, cam, 8006, level, 20));
    // (the lower one on the screen: closed)
    EXPECT_FALSE(BeatWayTask::WindowOpen(g, world(4600, 4700).mSligs, cam, 8006, level, 20));
    // (the top one off the screen: closed, there is nothing to take over)
    EXPECT_FALSE(BeatWayTask::WindowOpen(g, world(5500, 5500).mSligs, cam, 8006, level, 20));
}

// SY1: the rim take-over is built only where the Sligs' beats promise the overlap it needs whatever their phases. The Stock Yards'
// path 1's (4486..5609 over 4561..5509, the first on the screen 455 of its 840 frames) do not: 75..140 frames in 2 of 5 cycles.
TEST(BotBeats, RimTakeOverIsNotBuiltWhenTheOverlapIsShort)
{
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    NavGraph g;
    g.Build(in);
    SligAt top = GuardAt(4600, 1174, false, 2);
    top.mBeatMin = 4486;
    top.mBeatMax = 5609;
    top.mPauseLeft = 200;
    top.mPauseRight = 200;
    SligAt low = GuardAt(4700, 1278, true, 2);
    low.mBeatMin = 4561;
    low.mBeatMax = 5509;
    low.mPauseLeft = 200;
    low.mPauseRight = 200;
    const s32 cam = g.CameraOf(4536, 1272);
    EXPECT_LT(BeatWayTask::GuaranteedOverlap(g, top, low, cam), BeatWayTask::kWindowFrames);
    // (a long beat that is all on the screen against one that is mostly off it)
    top.mBeatMin = 4100;
    top.mBeatMax = 5100;
    low.mBeatMin = 5000;
    low.mBeatMax = 5600;
    EXPECT_GE(BeatWayTask::GuaranteedOverlap(g, top, low, cam), BeatWayTask::kWindowFrames);
}

// AO: measured at the Stock Yards' far pit, a running jump off the floor's cells: from 5 cells before a rim with a grab edge
// it hangs from it, from 4 it flies over and comes down two cells past, from 6 or more it falls short.
TEST(BotNav, NavGraphRunJumpOverAPitKeepsItsLandingAndAddsTheCatch)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 125, 100, 0));
    in.mLines.push_back(Line(200, 100, 300, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 200, 100, 224, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 rim = g.NodeAt(212, 100, false);
    ASSERT_GE(rim, 0);
    s32 plain = 0;
    s32 catching = 0;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind != EdgeKind::eRunJump || e.mLeft || e.mTo != rim)
        {
            continue;
        }
        if (e.mFeature >= 0)
        {
            catching++;
            EXPECT_EQ(e.mX, 87) << g.Text();
        }
        else
        {
            plain++;
            EXPECT_EQ(e.mX, 112) << g.Text();
        }
    }
    EXPECT_GE(plain, 1) << g.Text();
    EXPECT_GE(catching, 1) << g.Text();
    // no grab edge: no extra edge
    in.mFeatures.clear();
    NavGraph bare;
    bare.Build(in);
    for (const NavEdge& e : bare.Edges())
    {
        EXPECT_LT(e.mFeature, 0);
    }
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

TEST(BotBeatWay, HungEndCountsACatchingRunJump)
{
    NavInput in = AoSligPit();
    in.mLines[0] = Line(2076, 800, 2425, 800, 0);
    NavGraph g;
    g.Build(in);
    const s32 rim = g.NodeAt(2513, 800, false);
    s32 idx = -1;
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        const NavEdge& e = g.Edges()[i];
        if (e.mKind == EdgeKind::eRunJump && e.mTo == rim && e.mFeature >= 0)
        {
            idx = static_cast<s32>(i);
        }
    }
    ASSERT_GE(idx, 0) << g.Text();
    EXPECT_TRUE(BeatWayTask::HungEnd(g, {idx}, 1));
}

TEST(BotNav, EdgeCostCatchingRunJumpOnlyWithASligAtTheLanding)
{
    NavInput in = AoSligPit();
    in.mLines[0] = Line(2076, 800, 2425, 800, 0);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 2313, 800);
    const NavGraph& g = bot.Nav();
    const s32 rim = g.NodeAt(2513, 800, false);
    ASSERT_GE(rim, 0);
    s32 catching = -1;
    s32 plain = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Edges().size()); i++)
    {
        const NavEdge& e = g.Edges()[i];
        if (e.mKind == EdgeKind::eRunJump && e.mTo == rim)
        {
            (e.mFeature >= 0 ? catching : plain) = i;
        }
    }
    ASSERT_GE(catching, 0) << g.Text();
    ASSERT_GE(plain, 0) << g.Text();
    // no Slig at the landing: the catch is refused, even with a chaser sending him to that cell
    BotTestAccess::FleeBy(bot, plain);
    EXPECT_LT(BotTestAccess::CostOf(bot)(g.Edges()[catching]), 0);
    // an awake Slig level with the landing, facing it: the catch is taken, chaser or none
    BotTestAccess::SetSligs(bot, {GuardAt(2300, 800, false, 0)});
    EXPECT_GE(BotTestAccess::CostOf(bot)(g.Edges()[catching]), 0);
}

// ---- SY1 stage 2: "hello" to a Slig off its floor's end ----

// A floor that ends at 2425 with a Slig beat of 2100..2399, a floor over it, and (when with) a platform past the pit
static std::string GreetOffPlan(bool drop, bool levelCell, bool* built, bool landing = false, bool topSlig = false, std::string* names = nullptr, bool hang = true, bool* hangFact = nullptr)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2076, 800, 2425, 800, 0));
    if (!drop)
    {
        in.mLines.push_back(Line(2426, 800, 2743, 800, 0));
    }
    // (the way to hang under the cell: a floor past the pit under it, and a hoist between the two)
    if (hang)
    {
        if (drop)
        {
            in.mLines.push_back(Line(2560, 800, 2743, 800, 0));
        }
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 2600, 600, 2624, 795));
    }
    // (a floor a hundred under the end, where a Slig that walks off lands unhurt)
    if (landing)
    {
        in.mLines.push_back(Line(2400, 900, 2600, 900, 0));
    }
    // (the cell: over it, or on its own floor past the pit)
    in.mLines.push_back(levelCell ? Line(2502, 800, 2743, 800, 0) : Line(2440, 600, 2700, 600, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 8007, 2200, 776, 2224, 800);
    slig.mBeatMin = 2100;
    slig.mBeatMax = 2399;
    world.mEntities.push_back(slig);
    if (topSlig)
    {
        Entity top = MakeEntity(EntityKind::eSlig, 8006, 2500, 576, 2524, 600);
        top.mBeatMin = 2460;
        top.mBeatMax = 2680;
        top.mBeatTurnMax = 2655;
        world.mEntities.push_back(top);
    }
    const s32 abe = g.NodeAt(2113, 800, false);
    const Domain d = Domain::Build(g, world, abe, [](s32) { return true; }, false, true);
    if (names)
    {
        for (const Goap::Action& a : d.mActions)
        {
            *names += a.mName + "\n";
        }
    }
    *built = false;
    bool needs = false;
    for (const Goap::Action& a : d.mActions)
    {
        const bool greet = a.mName.find("Greet Slig#8007 off its floor's end") != std::string::npos;
        *built = *built || greet;
        for (const Goap::Fact& f : greet ? a.mPre : std::vector<Goap::Fact>{})
        {
            needs = needs || (f.mKey >= Key::Errand(0) && f.mKey < Key::Errand(0) + 100000);
        }
    }
    // (and the hoist up that ends in the cell gives it; the start has none, as he is not hung under it)
    bool gives = false;
    bool startHas = false;
    for (const Goap::Fact& f : d.mStart.Facts())
    {
        startHas = startHas || (f.mKey >= Key::Errand(0) && f.mKey < Key::Errand(0) + 100000);
    }
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Cross hoist_up", 0) == 0)
        {
            for (const Goap::Fact& f : a.mEffects)
            {
                gives = gives || (f.mKey >= Key::Errand(0) && f.mKey < Key::Errand(0) + 100000);
            }
        }
    }
    if (hangFact)
    {
        *hangFact = needs && (gives || !startHas);
    }
    return g.Text() + d.Text();
}

TEST(BotAoGreet, GreetOffBuiltForABeatEndAtADrop)
{
    bool built = false;
    const std::string text = GreetOffPlan(true, false, &built);
    EXPECT_TRUE(built) << text;
}

TEST(BotAoGreet, GreetOffNotBuiltWhenTheCellIsLevelWithIt)
{
    bool built = true;
    const std::string text = GreetOffPlan(true, true, &built);
    EXPECT_FALSE(built) << text;
}

TEST(BotAoGreet, GreetOffNotBuiltWithNoDropPastTheEnd)
{
    bool built = true;
    const std::string text = GreetOffPlan(false, false, &built);
    EXPECT_FALSE(built) << text;
}

TEST(BotAoGreet, GreetOffNotBuiltWhereTheFallIsSurvived)
{
    bool built = true;
    const std::string text = GreetOffPlan(true, false, &built, true);
    EXPECT_FALSE(built) << text;
}

TEST(BotAoGreet, GreetOffPressesOnlyInsideTheWindow)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 cam = g.CameraOf(2300, 795);
    std::vector<SligAt> all;
    SligAt slig = GuardAt(2399 - 90, 800, false, 1);
    slig.mId = 8007;
    all.push_back(slig);
    EXPECT_FALSE(GreetOffTask::PressNow(g, all[0], true, 1, 2399, cam, all));
    all[0].mX = 2399 - 65;
    EXPECT_TRUE(GreetOffTask::PressNow(g, all[0], true, 1, 2399, cam, all));
    all[0].mX = 2399 - 30;
    EXPECT_FALSE(GreetOffTask::PressNow(g, all[0], true, 1, 2399, cam, all));
    // standing, or facing the other way: not
    all[0].mX = 2399 - 65;
    EXPECT_FALSE(GreetOffTask::PressNow(g, all[0], false, 1, 2399, cam, all));
    all[0].mFacingLeft = true;
    EXPECT_FALSE(GreetOffTask::PressNow(g, all[0], true, 1, 2399, cam, all));
}

TEST(BotAoGreet, GreetOffWaitsWhileAnotherSligIsOnTheScreen)
{
    NavGraph g;
    g.Build(AoSligPit());
    const s32 cam = g.CameraOf(2300, 795);
    std::vector<SligAt> all;
    SligAt slig = GuardAt(2399 - 65, 800, false, 1);
    slig.mId = 8007;
    all.push_back(slig);
    SligAt other = GuardAt(2600, 600, true, 1);
    other.mId = 8006;
    all.push_back(other);
    EXPECT_FALSE(GreetOffTask::PressNow(g, all[0], true, 1, 2399, cam, all));
    // asleep, or on another screen: it is not in the way
    all[1].mAsleep = true;
    EXPECT_TRUE(GreetOffTask::PressNow(g, all[0], true, 1, 2399, cam, all));
    all[1].mAsleep = false;
    all[1].mX = 3400;
    EXPECT_TRUE(GreetOffTask::PressNow(g, all[0], true, 1, 2399, cam, all));
}

// SY1: the "hello" off a floor's end, and the climb to its cell, are begun only with frames enough before a Slig level with the cell
// is on its screen (BeatWayTask::AwayFrames, GreetOffTask::Room): at the Stock Yards' f=1414 the word was said as Slig#8006 was due on the
// top floor's screen 38 frames on, and it shot him there, and the Mudokons between them, as he went down.
static NavGraph GreetFloors()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(4336, 1278, 4450, 1278, 0));
    in.mLines.push_back(Line(4526, 1278, 5000, 1278, 0));
    in.mLines.push_back(Line(5000, 1278, 5535, 1278, 0));
    in.mLines.push_back(Line(4336, 1174, 5000, 1174, 0));
    in.mLines.push_back(Line(5000, 1174, 5635, 1174, 0));
    NavGraph g;
    g.Build(in);
    return g;
}

static std::vector<SligAt> GreetSligs(s32 topX)
{
    SligAt top = GuardAt(topX, 1174, false, 2);
    top.mId = 8006;
    top.mSeen = true;
    top.mBeatMin = 4486;
    top.mBeatMax = 5609;
    SligAt low = GuardAt(5448, 1278, false, 2);
    low.mId = 8007;
    low.mSeen = true;
    low.mBeatMin = 4561;
    low.mBeatMax = 5509;
    return {top, low};
}

TEST(BotBeats, AwayFramesCountsTheFramesBeforeALevelSligIsOnTheScreen)
{
    const NavGraph g = GreetFloors();
    const s32 cam = g.CameraOf(5400, 1170);
    ASSERT_NE(cam, g.CameraOf(4536, 1170));
    const auto top = [](const SligAt& s)
    { return s.mId == 8006; };
    // (the screen's cells end at 4700, and it comes onto the next at its near edge)
    const s32 far = BeatWayTask::AwayFrames(g, GreetSligs(4400), cam, top);
    const s32 near = BeatWayTask::AwayFrames(g, GreetSligs(4600), cam, top);
    EXPECT_GT(far, near);
    EXPECT_GT(near, 20);
    // (it walks 2.75 a frame: 200 further off is some 73 frames more)
    EXPECT_NEAR(far - near, 73, 10);
    // (on the screen already: none)
    EXPECT_EQ(BeatWayTask::AwayFrames(g, GreetSligs(5400), cam, top), 0);
    // (the Slig that is not counted, or one asleep: never there)
    EXPECT_GE(BeatWayTask::AwayFrames(g, GreetSligs(5400), cam, [](const SligAt& s)
                                      { return s.mId == 1; }),
              400);
    std::vector<SligAt> asleep = GreetSligs(5400);
    asleep[0].mAsleep = true;
    EXPECT_GE(BeatWayTask::AwayFrames(g, asleep, cam, top), 400);
}

TEST(BotBeats, FramesToReachCountsTheFramesToTheNextTimeItWalksPastAPlace)
{
    const NavGraph g = GreetFloors();
    // (on the lower floor, 4526..5535: at 4600 walking right, 5.. frames to 4650 at 2.75 a frame; past 4550 it is not there for a whole beat)
    SligAt low = GuardAt(4550, 1278, false, 2);
    low.mId = 8007;
    low.mSeen = true;
    low.mBeatMin = 4561;
    low.mBeatMax = 5509;
    EXPECT_NEAR(BeatWayTask::FramesToReach(g, low, 4600, 1), 18, 6);
    low.mX = 4650;
    EXPECT_EQ(BeatWayTask::FramesToReach(g, low, 4600, 1), 480);
    // (walking the other way it is not walking past going right: not till it has been to the end of its beat and turned)
    low.mFacingLeft = true;
    EXPECT_GT(BeatWayTask::FramesToReach(g, low, 4700, 1), 40);
}

TEST(BotAoGreet, ASligSeenAwakeIsNotWokenAgainByTheTakeOversWakingRun)
{
    World w;
    Entity e = MakeEntity(EntityKind::eSlig, 8006, 4400, 1150, 4450, 1174);
    e.mState = 1;
    w.mEntities.push_back(e);
    // (not loaded: asleep, as the map has it)
    EXPECT_TRUE(::Bot::Bot::SligAsleepNow(w, 8006));
    SligAt seen = GuardAt(4500, 1174, false, 2);
    seen.mId = 8006;
    w.mSligs.push_back(seen);
    EXPECT_FALSE(::Bot::Bot::SligAsleepNow(w, 8006));
    w.mSligs[0].mAsleep = true;
    EXPECT_TRUE(::Bot::Bot::SligAsleepNow(w, 8006));
}

TEST(BotAoGreet, GreetOffRoomNeedsTheFramesToLeaveBeforeALevelSligIsDue)
{
    const NavGraph g = GreetFloors();
    const s32 cell = g.NodeAt(5560, 1174, false);
    ASSERT_GE(cell, 0);
    // (Slig#8006 off the cell's screen 37 frames from it: no room for the word and the way down; 110 off: room)
    EXPECT_FALSE(GreetOffTask::Room(g, GreetSligs(4600), 8007, cell, GreetOffTask::kAnswerFrames + GreetOffTask::kLeaveFrames));
    EXPECT_TRUE(GreetOffTask::Room(g, GreetSligs(4400), 8007, cell, GreetOffTask::kAnswerFrames + GreetOffTask::kLeaveFrames));
    // (the Slig greeted is on the floor below: it does not count against the room, nor does one asleep)
    std::vector<SligAt> low = GreetSligs(5400);
    low[0].mAsleep = true;
    EXPECT_TRUE(GreetOffTask::Room(g, low, 8007, cell, 300));
}

// A pair take-over (the other Slig shoots the one taken over) is also built with the other Slig dead first where an action kills it: the
// "hello" off its floor's end, then the one taken over alone from the cells the other kept him out of
static std::string PairWithAGreet(bool drop, bool* greeted, std::string* names, bool deadOther = false)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 314, drop ? 2425 : 2663, 314, 0));
    in.mLines.push_back(Line(2463, 213, 2663, 213, 0));
    // (the way to hang under the cell: a floor past the pit under it, and a hoist between the two)
    if (drop)
    {
        in.mLines.push_back(Line(2540, 314, 2740, 314, 0));
    }
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 2600, 213, 2624, 310));
    NavGraph g;
    g.Build(in);
    World world;
    Entity a = MakeEntity(EntityKind::eSlig, 2000, 2250, 290, 2274, 314);
    a.mBeatMin = 2304;
    a.mBeatMax = 2425;
    a.mBeatTurnMax = 2400;
    world.mEntities.push_back(a);
    Entity b = MakeEntity(EntityKind::eSlig, 2001, 2300, 290, 2324, 314);
    b.mBeatMin = 2304;
    b.mBeatMax = 2425;
    b.mBeatTurnMax = 2400;
    if (deadOther)
    {
        world.mFleechKilled.insert(2001);
    }
    world.mEntities.push_back(b);
    const s32 abe = g.NodeAt(2538, 213, false);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    *greeted = false;
    for (const Goap::Action& act : d.mActions)
    {
        *names += act.mName + "\n";
        *greeted = *greeted || act.mName.find("Greet Slig#2001") != std::string::npos;
    }
    return g.Text() + d.Text();
}

TEST(BotAoGreet, ATakeOverIsAlsoBuiltWithTheOtherSligDeadFirstWhereAGreetKillsIt)
{
    bool greeted = false;
    std::string names;
    const std::string text = PairWithAGreet(true, &greeted, &names);
    EXPECT_TRUE(greeted) << names;
    EXPECT_NE(names.find("Take over Slig#2000 for Slig#2001 to shoot"), std::string::npos) << names;
    EXPECT_NE(names.find(", Slig#2001 dead first"), std::string::npos) << names << text;
    // with no drop for it there is no hello, and no such take-over
    names.clear();
    PairWithAGreet(false, &greeted, &names);
    EXPECT_FALSE(greeted);
    EXPECT_EQ(names.find(", Slig#2001 dead first"), std::string::npos) << names;
}

// A Slig that was got rid of (a greeted one that walked off its floor's end) is dead for the plans after it: the one taken over is not
// planned as one of a pair with it
TEST(BotAoGreet, ASligGotRidOfIsNotAPairMate)
{
    bool greeted = false;
    std::string names;
    PairWithAGreet(true, &greeted, &names, true);
    EXPECT_EQ(names.find("for Slig#2001 to shoot"), std::string::npos) << names;
    EXPECT_NE(names.find("Take over Slig#2000 and burst it"), std::string::npos) << names;
}

TEST(BotAoGreet, TheAoChantIsHeldWhileTheSligToTakeOverIsOffTheScreen)
{
    // Abe::Motion_150_Chant picks the Slig 70 frames after the last frame with none on his screen: let go of while it is off, a beat that
    // has it on the screen for 108 frames never gives the 100 it needs
    EXPECT_TRUE(::Bot::ClearSligTask::ChantWhileOff(false));
    EXPECT_FALSE(::Bot::ClearSligTask::ChantWhileOff(true));
}

TEST(BotBeats, ABeatWayEndsWhereAPortalLetsHimOutWhenTheNextCrossingStartsThere)
{
    ::Bot::BeatWayTask way("w", 3);
    EXPECT_FALSE(way.IsDoneAt(4));
    EXPECT_TRUE(way.IsDoneAt(3));
    way.AlsoDoneWhere([](s32 n) { return n == 4; });
    EXPECT_TRUE(way.IsDoneAt(4));
    EXPECT_FALSE(way.IsDoneAt(5));
}

TEST(BotAoGreet, TheChantIsHeldWhileTheSligToTakeOverIsOffTheScreenForAnAoSaveAll)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 214, 2400, 214, 0));
    for (const bool saves : {true, false})
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, saves, 375, 214);
        BotTestAccess::TheWorld(bot).mEntities.push_back(MakeEntity(EntityKind::eSlig, 9003, 1488, 174, 1512, 214));
        SligAt s;
        s.mX = 1500;
        s.mY = 214;
        s.mId = 9003;
        s.mSeen = true;
        s.mBeatMin = 1400;
        s.mBeatMax = 1700;
        BotTestAccess::SetSligs(bot, {s});
        std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
        task->Taking(9003);
        bool chanted = false;
        for (s32 i = 0; i < 6; i++)
        {
            const TaskStep step = task->Next(bot, "");
            ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
            chanted = chanted || (step.mPrim.mBits & static_cast<u32>(Btn::eChant)) != 0;
        }
        // (off his screen, the chant is kept up for a save-all: let go of, the Slig is never picked)
        EXPECT_EQ(chanted, saves);
    }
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

TEST(BotGoTo, ATryAfterADeathHasSligInLineWhenAnAwakeSligIsLevelWithHimOnHisScreen)
{
    const NavGraph g = GreetFloors();
    World world;
    SligAt low = GuardAt(4711, 1278, true, 0);
    low.mId = 8007;
    world.mSligs = {low};
    EXPECT_TRUE(GoToTask::SligHasHimInLine(g, world, 4436, 1277, false));
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::SligHasHimInLine(g, world, 4436, 1277, false));
    world.mSligs[0].mAsleep = false;
    EXPECT_FALSE(GoToTask::SligHasHimInLine(g, world, 4436, 1174, false));
    EXPECT_FALSE(GoToTask::SligHasHimInLine(g, world, 5800, 1277, false));
}

TEST(BotGoTo, AFallThatLandsLevelWithAnAwakeSligIsOneInItsLine)
{
    const NavGraph g = GreetFloors();
    World world;
    SligAt low = GuardAt(5410, 1278, true, 0);
    low.mId = 8007;
    world.mSligs = {low};
    // (a fall from the top floor to a cell of the bottom floor, and one to the top floor's own cell)
    NavEdge fall;
    fall.mKind = EdgeKind::eFall;
    NavEdge plain = fall;
    for (std::size_t n = 0; n < g.Nodes().size(); n++)
    {
        if (g.Nodes()[n].mY > 1200 && g.Nodes()[n].mX > 5000)
        {
            fall.mTo = static_cast<s32>(n);
        }
        if (g.Nodes()[n].mY < 1200 && g.Nodes()[n].mX > 5000)
        {
            plain.mTo = static_cast<s32>(n);
        }
    }
    ASSERT_GT(g.Nodes()[fall.mTo].mY, 1200);
    ASSERT_LT(g.Nodes()[plain.mTo].mY, 1200);
    EXPECT_TRUE(GoToTask::FallLandsInLine(g, world, fall));
    EXPECT_FALSE(GoToTask::FallLandsInLine(g, world, plain));
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::FallLandsInLine(g, world, fall));
}

TEST(BotBeats, DashBeforeTakesTheDashWhereStandingEndsExposedWithNoUnseenWayBeforeIt)
{
    using Open = std::function<bool(bool, s32)>;
    // (1) shut unseen, the dash open now, exposed at 60 with no unseen window before it: at once
    const Open now = [](bool dash, s32)
    { return dash; };
    EXPECT_EQ(BeatWayTask::DashBefore(60, now), 0);
    // (2) the same with an unseen window at 20 before it: waited for
    const Open quiet = [](bool dash, s32 lead)
    { return dash || lead == 20; };
    EXPECT_EQ(BeatWayTask::DashBefore(60, quiet), -1);
    // (3) the dash shut now, open from 12 on, before 60: waits till then
    const Open later = [](bool dash, s32 lead)
    { return dash && lead >= 12; };
    EXPECT_EQ(BeatWayTask::DashBefore(60, later), 12);
    // (4) the dash opens only after he is exposed: none
    const Open tooLate = [](bool dash, s32 lead)
    { return dash && lead >= 60; };
    EXPECT_EQ(BeatWayTask::DashBefore(60, tooLate), -1);
}

TEST(BotBeats, HungAtARimHeComesUpOnlyWhenNoLevelSligIsOnTheScreenForTheClimb)
{
    const NavGraph g = GreetFloors();
    s32 top = -1;
    for (std::size_t n = 0; n < g.Nodes().size(); n++)
    {
        if (g.Nodes()[n].mY < 1200 && (top < 0 || g.Nodes()[n].mX > g.Nodes()[top].mX))
        {
            top = static_cast<s32>(n);
        }
    }
    ASSERT_GE(top, 0);
    World world;
    // (a Slig on that floor, on the screen and watching: he stays hung)
    SligAt on = GuardAt(g.Nodes()[top].mX - 50, 1174, false, 2);
    on.mId = 8006;
    on.mSeen = true;
    on.mBeatMin = 4486;
    on.mBeatMax = 5609;
    world.mSligs = {on};
    EXPECT_FALSE(BeatWayTask::PullUpWindowOpen(g, world, top));
    // (off the screen and not back for longer than the climb: up)
    world.mSligs[0] = GuardAt(4000, 1174, false, 2);
    world.mSligs[0].mId = 8006;
    world.mSligs[0].mSeen = true;
    world.mSligs[0].mBeatMin = 3300;
    world.mSligs[0].mBeatMax = 3700;
    EXPECT_TRUE(BeatWayTask::PullUpWindowOpen(g, world, top));
    // (off the screen, but its beat brings it back too soon: stays hung)
    world.mSligs[0].mBeatMax = 5609;
    world.mSligs[0].mX = 4500;
    EXPECT_FALSE(BeatWayTask::PullUpWindowOpen(g, world, top));
    // (one on the floor below is not level with the top: no matter)
    world.mSligs[0] = GuardAt(5448, 1278, false, 2);
    world.mSligs[0].mBeatMin = 4486;
    world.mSligs[0].mBeatMax = 5509;
    EXPECT_TRUE(BeatWayTask::PullUpWindowOpen(g, world, top));
}

TEST(BotAoGreet, GreetOffIsExposedFromTheClimbToTheWayDownAndNotWhileHung)
{
    EXPECT_FALSE(GreetOffTask::ExposedWhen(false, false, false));
    EXPECT_TRUE(GreetOffTask::ExposedWhen(true, false, false));
    EXPECT_TRUE(GreetOffTask::ExposedWhen(false, true, false));
    EXPECT_TRUE(GreetOffTask::ExposedWhen(false, false, true));
    GreetOffTask fresh(8007, 0, 1);
    EXPECT_FALSE(fresh.Exposed());
}

// AO, saving them: a greeting is made from the top of a hoist he can hang under unseen, not from a floor cell in the open
TEST(BotAoGreet, GreetOffNotBuiltFromACellWithNoHangUnderIt)
{
    bool built = false;
    GreetOffPlan(true, false, &built);
    EXPECT_TRUE(built);
    built = true;
    const std::string text = GreetOffPlan(true, false, &built, false, false, nullptr, false);
    EXPECT_FALSE(built) << text;
}

static NavInput ErrandHoist()
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2000, 600, 2900, 600, 0));
    in.mLines.push_back(Line(2000, 800, 2900, 800, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 2400, 600, 2424, 795));
    return in;
}

// The hang a greeting follows a crossing from: a hoist up whose end is the greeting's cell and whose start is where the hoist down from
// that cell ends. Any other crossing, or no greeting after it, is not one.
TEST(BotAoGreet, ErrandHangOf_ACrossBeforeAGreetingFromItsEnd)
{
    NavGraph g;
    g.Build(ErrandHoist());
    const s32 top = NodeNear(g, 2412, 600);
    const s32 foot = NodeNear(g, 2412, 800);
    ASSERT_GE(top, 0) << g.Text();
    ASSERT_GE(foot, 0);
    const NavEdge* up = FindEdge(g, foot, top, EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr) << g.Text();
    const s32 upIdx = static_cast<s32>(up - &g.Edges()[0]);
    s32 home = -1;
    for (const NavEdge& e : g.Edges())
    {
        home = e.mFrom == top && e.mKind == EdgeKind::eHoistDown ? e.mTo : home;
    }
    ASSERT_EQ(home, foot) << g.Text();
    DomainStep greet;
    greet.mKind = StepKind::eGreetOff;
    greet.mEdge = top;
    EXPECT_EQ(::Bot::Bot::ErrandHangOf(g, upIdx, &greet), foot);
    // (no greeting next, or another kind of step, or a greeting from another cell)
    EXPECT_EQ(::Bot::Bot::ErrandHangOf(g, upIdx, nullptr), -1);
    DomainStep other = greet;
    other.mKind = StepKind::eCross;
    EXPECT_EQ(::Bot::Bot::ErrandHangOf(g, upIdx, &other), -1);
    other = greet;
    other.mEdge = NodeNear(g, 2700, 600);
    EXPECT_EQ(::Bot::Bot::ErrandHangOf(g, upIdx, &other), -1);
    // (a crossing that is not a hoist up)
    s32 walk = -1;
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        walk = g.Edges()[i].mKind == EdgeKind::eWalk ? static_cast<s32>(i) : walk;
    }
    ASSERT_GE(walk, 0);
    EXPECT_EQ(::Bot::Bot::ErrandHangOf(g, walk, &greet), -1);
}

// Hung where the greeting after the crossing starts: the crossing is done there, with none of a hang's holds; hung anywhere else, as before
TEST(BotAoGreet, HungAtTheErrandHangTheCrossingIsDoneAndHandsOver)
{
    struct Probe final : Task
    {
        std::string Name() const override
        {
            return "probe";
        }
        TaskStep Next(::Bot::Bot&, const std::string&) override
        {
            asked = true;
            return TaskStep::Done();
        }
        bool asked = false;
    };
    const NavInput in = ErrandHoist();
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 2412, 800);
        BotTestAccess::Hang(bot, true);
        const s32 foot = bot.AbeNode();
        const s32 top = NodeNear(bot.Nav(), 2412, 600);
        ASSERT_GE(foot, 0);
        ASSERT_GE(top, 0) << bot.Nav().Text();
        // (a crossing by BeatWay: the greeting is asked the moment he is hung there)
        auto probe = std::make_unique<Probe>();
        const Probe* seen = probe.get();
        BeatWayTask way("up", top, std::move(probe));
        way.ErrandHang(foot);
        EXPECT_EQ(way.Next(bot, "").mKind, TaskStep::Kind::eDone);
        EXPECT_TRUE(seen->asked);
        // (and by GoTo: done at once)
        GoToTask go("up", [top](s32 n)
                    { return n == top; });
        go.ErrandHang(foot);
        EXPECT_EQ(go.Next(bot, "").mKind, TaskStep::Kind::eDone);
        // (not told of the hang: no hand-over)
        auto probe2 = std::make_unique<Probe>();
        const Probe* seen2 = probe2.get();
        BeatWayTask plain("up", top, std::move(probe2));
        plain.Next(bot, "");
        EXPECT_FALSE(seen2->asked);
        GoToTask plainGo("up", [top](s32 n)
                         { return n == top; });
        EXPECT_NE(plainGo.Next(bot, "").mKind, TaskStep::Kind::eDone);
        // (told of another hang: no hand-over here)
        auto probe3 = std::make_unique<Probe>();
        const Probe* seen3 = probe3.get();
        BeatWayTask elsewhere("up", top, std::move(probe3));
        elsewhere.ErrandHang(top);
        elsewhere.Next(bot, "");
        EXPECT_FALSE(seen3->asked);
    }
}

// A greeting up from a hang does not travel: started anywhere but hung under its cell, it fails, and the crossing is planned again
TEST(BotAoGreet, GreetOffNotHungUnderItsCellFails)
{
    const NavInput in = ErrandHoist();
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 2700, 800);
    World& world = BotTestAccess::TheWorld(bot);
    Entity slig = MakeEntity(EntityKind::eSlig, 8007, 2500, 576, 2524, 600);
    slig.mBeatMin = 2360;
    slig.mBeatMax = 2680;
    world.mEntities.push_back(slig);
    const s32 top = NodeNear(bot.Nav(), 2412, 600);
    ASSERT_GE(top, 0) << bot.Nav().Text();
    GreetOffTask task(8007, top, 1);
    const TaskStep step = task.Next(bot, "");
    ASSERT_EQ(step.mKind, TaskStep::Kind::eFailed);
    EXPECT_NE(step.mWhy.find("not hung under the cell"), std::string::npos) << step.mWhy;
}

// ---- the Scrabanian Temple's path 1: the stand at a kennel's mouth (research/temple_s1_kennel_plan.md) ----

// A kennel's Slog let out up to 20 px in front of its target runs past, is asked to stop running (13 frames, 53 px), turns and runs again: it leaps
// 23 frames after it came out. One let out nearer than 3 cells behind the host in front of it leaps at its next chance: 5. The measured reach in frames
// at 186, 161, 211 and 132 px, and at the far kennel's 336 px. Half scale: the velocities and the 3 cells halved.
TEST(BotSlog, ASlogLetOutJustBehindItsTargetRunsPastAndNeeds23Frames)
{
    EXPECT_EQ(Domain::AoSlogLeapFrames(186, false), 21);
    EXPECT_EQ(Domain::AoSlogLeapFrames(161, false), 16);
    EXPECT_EQ(Domain::AoSlogLeapFrames(211, false), 24);
    EXPECT_EQ(Domain::AoSlogLeapFrames(132, false), 13);
    EXPECT_EQ(Domain::AoSlogLeapFrames(336, false), 45);
    EXPECT_EQ(Domain::AoSlogLeapFrames(7, false), 23);
    EXPECT_EQ(Domain::AoSlogLeapFrames(20, false), 23);
    EXPECT_EQ(Domain::AoSlogLeapFrames(21, false), 5);
    EXPECT_EQ(Domain::AoSlogLeapFrames(32, false), 5);
    // half scale: every distance the same fraction
    EXPECT_EQ(Domain::AoSlogLeapFrames(3, true), Domain::AoSlogLeapFrames(7, false) > 0 ? Domain::AoSlogLeapFrames(3, true) : -1);
    EXPECT_EQ(Domain::AoSlogLeapFrames(10, true), 23);
    EXPECT_EQ(Domain::AoSlogLeapFrames(11, true), 5);
    EXPECT_EQ(Domain::AoSlogLeapFrames(168, true), 45);
}

// The kennels' true spawn points: the TLV's left edge, as SlogSpawner makes the Slog there, not the centre the world's spawner list holds (12 px
// off), and which way it comes out and at what scale
TEST(BotGameView, AKennelsSpawnPointIsItsTlvsLeftEdge)
{
    relive::Path_SlogSpawner tlv;
    tlv.mTopLeftX = 610;
    tlv.mBottomRightX = 634 + 24;
    tlv.mStartDirection = relive::Path_SlogSpawner::StartDirection::eLeft;
    tlv.mScale = relive::reliveScale::eFull;
    EXPECT_EQ(GameView::KennelSpawn(tlv), (std::array<s32, 3>{610, 1, 0}));
    tlv.mStartDirection = relive::Path_SlogSpawner::StartDirection::eRight;
    tlv.mScale = relive::reliveScale::eHalf;
    EXPECT_EQ(GameView::KennelSpawn(tlv), (std::array<s32, 3>{610, 0, 1}));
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
    in.mIsAe = false;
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

// After a shot, no turn for the other kennel: the Slig stands facing the way it did, for as long as a Slog of either kennel is about or comes
TEST(BotSlig, AtAKennelsMouthItDoesNotTurnForTheOtherKennelAfterAShot)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 615, 319);
    World& w = BotTestAccess::TheWorld(bot);
    const World k = KennelsAt279And622();
    w.mSlogSpawners = k.mSlogSpawners;
    w.mSlogSpawnAt = k.mSlogSpawnAt;
    w.mSlogSpawnersSpent = k.mSlogSpawnersSpent;
    w.mSwitches[51] = 1;
    w.mSwitches[52] = 1;
    SligAt me;
    me.mX = 615;
    me.mY = 319;
    me.mPossessed = true;
    me.mFacingLeft = true;
    me.mMotion = 14;
    BotTestAccess::SetSligs(bot, {me});
    // the right kennel's Slog was shot; the left one's is seen on the screen's far side, running at it
    SlogAt slog;
    slog.mX = 340;
    slog.mY = 319;
    w.mSlogs.push_back(slog);
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->WalkInto(1, {0, 1});
    for (s32 i = 0; i < 20; i++)
    {
        BotTestAccess::Put(bot, 615, 319);
        const TaskStep step = task->Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
        EXPECT_EQ(step.mPrim.mBits & (static_cast<u32>(Btn::eLeft) | static_cast<u32>(Btn::eRight)), 0u) << i;
    }
}

// Walked into the kennels' zone and stood on its last cell, the kennels' switch not on yet and no Slog seen: held there, not the burst's chant that
// gives the Slig up. The Scrabanian Temple's path 1: stepped onto 615, it chanted at once and was out of the Slig before the first Slog came.
TEST(BotSlig, StoodInTheZoneBeforeTheKennelsAreGoingItIsHeldNotGivenUp)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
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
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->WalkInto(0, {0, 1});
    for (s32 i = 0; i < 12; i++)
    {
        BotTestAccess::Put(bot, 615, 319);
        const TaskStep step = task->Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim) << i;
        EXPECT_EQ(step.mPrim.mBits & static_cast<u32>(Btn::eChant), 0u) << i;
    }
}

// A Slig walked into the kennels' zone over a screen's edge goes the last cells before the edge a step at a time (a press of one frame while it stands):
// stepped over, it lands on the edge cell of the next screen; walked on and let go of after it, it ends 50 px further in, on the worst cell. From
// far off the screen's edge: a walk, as before.
TEST(BotSlig, WalkedIntoTheZoneOverAScreensEdgeTheLastCellsAreSteps)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    in.mLines.push_back(Line(1264, 319, 1639, 319, 0));
    const auto first = [&](s32 x)
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 1589, 213);
        World& w = BotTestAccess::TheWorld(bot);
        const World k = KennelsAt279And622();
        w.mSlogSpawners = k.mSlogSpawners;
        w.mSlogSpawnAt = k.mSlogSpawnAt;
        w.mSlogSpawnersSpent = k.mSlogSpawnersSpent;
        SligAt me;
        me.mX = x;
        me.mY = 319;
        me.mPossessed = true;
        me.mFacingLeft = true;
        BotTestAccess::SetSligs(bot, {me});
        const s32 cell = bot.Nav().NodeAt(615, 319, false);
        std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
        task->WalkInto(cell + 1, {0, 1});
        TaskStep step;
        for (s32 i = 0; i < 4; i++)
        {
            step = task->Next(bot, "");
        }
        return step;
    };
    const TaskStep near = first(1339);
    ASSERT_EQ(near.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(near.mPrim.mFrames, 1);
    const TaskStep far = first(1639);
    ASSERT_EQ(far.mKind, TaskStep::Kind::ePrim);
    EXPECT_GT(far.mPrim.mFrames, 1);
}

// ---- ZWindow (research/bgsligs_plan.md, W4): the frames it is certain a Slig of the background cannot look at a leg ----
static ZWindow::Slig ZSligOnABeat(s32 x, bool left, ZWindow::Phase phase)
{
    ZWindow::Slig s;
    s.mX = x;
    s.mFacingLeft = left;
    s.mPhase = phase;
    s.mLeftEnd = 7350;
    s.mRightEnd = 8514;
    s.mPauseLeft = 30;
    s.mPauseRight = 30;
    // (the least stand SEEN of it: here the data's 30 happened to be seen)
    s.mLeastStand = 30;
    return s;
}

static ZWindow::Leg ZLegOnTwoScreens()
{
    ZWindow::Leg leg;
    leg.mXa = 7500;
    leg.mXb = 7800;
    leg.mScreenLo = 7000;
    leg.mScreenHi = 8000;
    return leg;
}

TEST(BotZWindow, FramesCertainByWhatIsSeen)
{
    const ZWindow::Params p = ZWindow::ParamsFor(false);
    const ZWindow::Leg leg = ZLegOnTwoScreens();
    // On the screen, facing a place of the leg: 0, walking or standing
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7600, false, ZWindow::Phase::eWalk), leg, p), 0);
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7600, true, ZWindow::Phase::eStand), leg, p), 0);
    // Walking away, 100 px from its end: 100 / 1.5 (67 frames), the least stand seen 30, the turn 9
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7450, true, ZWindow::Phase::eWalk), leg, p), 67 + 30 + 9);
    // Standing at its end, back to the leg, seen standing 12 frames: 18 more, and the turn
    ZWindow::Slig stood = ZSligOnABeat(7350, true, ZWindow::Phase::eStand);
    stood.mStoodFor = 12;
    EXPECT_EQ(ZWindow::FramesCertain(stood, leg, p), 18 + 9);
    // The data's pause is not used: with no stand seen yet the least is 0, with the least seen (AO m3.trace 15; AE's Barracks 10, pause
    // 30 fixed, 11..13 and 21..22) that
    ZWindow::Slig unseen = ZSligOnABeat(7450, true, ZWindow::Phase::eWalk);
    unseen.mLeastStand = 0;
    EXPECT_EQ(ZWindow::FramesCertain(unseen, leg, p), 67 + 9);
    unseen.mLeastStand = 15;
    EXPECT_EQ(ZWindow::FramesCertain(unseen, leg, p), 67 + 15 + 9);
    unseen.mLeastStand = 11;
    unseen.mPauseLeft = 30;
    unseen.mPauseRight = 30;
    EXPECT_EQ(ZWindow::FramesCertain(unseen, leg, p), 67 + 11 + 9);
    // (AE: the timer it is read from)
    stood.mPauseLeftNow = 7;
    EXPECT_EQ(ZWindow::FramesCertain(stood, leg, p), 7 + 9);
    // On the next screen, 150 px from the edge, walking towards this one: 100 frames
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(6850, false, ZWindow::Phase::eWalk), leg, p), 100);
    // Turning, or in its shoot motion, on the screen: 0
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7450, true, ZWindow::Phase::eTurn), leg, p), 0);
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7450, true, ZWindow::Phase::eShoot), leg, p), 0);
    // No beat known: nothing is certain
    ZWindow::Slig none = ZSligOnABeat(7450, true, ZWindow::Phase::eWalk);
    none.mLeftEnd = 0;
    none.mRightEnd = 0;
    EXPECT_EQ(ZWindow::FramesCertain(none, leg, p), 0);
    // The most speed it has: faster, sooner
    ZWindow::Params fast = p;
    fast.mSpeed100 = 300;
    EXPECT_LT(ZWindow::FramesCertain(ZSligOnABeat(7450, true, ZWindow::Phase::eWalk), leg, fast), 67 + 30 + 9);
}

TEST(BotZWindow, VoidAfterAShotOrAWord)
{
    const ZWindow::Params p = ZWindow::ParamsFor(false);
    const ZWindow::Slig word = ZSligOnABeat(6850, false, ZWindow::Phase::eOther);
    EXPECT_TRUE(ZWindow::Void(word));
    EXPECT_EQ(ZWindow::FramesCertain(word, ZLegOnTwoScreens(), p), 0);
    // The game's motions as phases: AO 43 and AE 42 are the shoot motion, 22 (AO) a word
    EXPECT_EQ(ZWindow::PhaseOf(false, 43, false), ZWindow::Phase::eShoot);
    EXPECT_EQ(ZWindow::PhaseOf(true, 42, false), ZWindow::Phase::eShoot);
    EXPECT_EQ(ZWindow::PhaseOf(false, 22, true), ZWindow::Phase::eOther);
    EXPECT_EQ(ZWindow::PhaseOf(false, 5, true), ZWindow::Phase::eTurn);
    EXPECT_EQ(ZWindow::PhaseOf(false, 0, true), ZWindow::Phase::eStand);
    EXPECT_EQ(ZWindow::PhaseOf(false, 0, false), ZWindow::Phase::eWalk);
}

TEST(BotZWindow, TheLegFitsWhenEverySligIsLateEnough)
{
    const ZWindow::Params p = ZWindow::ParamsFor(false);
    const ZWindow::Leg leg = ZLegOnTwoScreens();
    std::vector<ZWindow::Slig> sligs = {ZSligOnABeat(7450, true, ZWindow::Phase::eWalk), ZSligOnABeat(6850, false, ZWindow::Phase::eWalk)};
    // The least is the second's 100
    EXPECT_EQ(ZWindow::FramesCertain(sligs, leg, p), 100);
    EXPECT_TRUE(ZWindow::Fits(sligs, leg, p, 90));
    EXPECT_FALSE(ZWindow::Fits(sligs, leg, p, 91));
    // One that looks now: no leg fits
    sligs.push_back(ZSligOnABeat(7600, false, ZWindow::Phase::eWalk));
    EXPECT_FALSE(ZWindow::Fits(sligs, leg, p, 1));
    // None: any leg
    EXPECT_TRUE(ZWindow::Fits({}, leg, p, 5000));
}

TEST(BotZWindow, TheMarginBetweenScreensCostsASligNoFrames)
{
    ZWindow::Params p = ZWindow::ParamsFor(false);
    ZWindow::Leg leg;
    leg.mXa = 8471;
    leg.mXb = 8709;
    leg.mScreenLo = 8437;
    leg.mScreenHi = 8770;
    ZWindow::Slig s = ZSligOnABeat(7778, false, ZWindow::Phase::eWalk);
    // As one floor: 659 px at 1.5 is some 440 frames
    EXPECT_GT(ZWindow::FramesCertain(s, leg, p), 400);
    // With the margin of 7808..8437 a Slig put on the next screen in the frame it walks off this one: 30 px, 20 frames, and on
    p.mGaps.push_back({7808, 8437});
    const s32 frames = ZWindow::FramesCertain(s, leg, p);
    EXPECT_GE(frames, 18);
    EXPECT_LE(frames, 24);
}

// ---- ZCrossing: the one owner of the way over a screen with Sligs in the background (AO) ----
// AO's floor cells of a screen are 240..615 of its 1024 (every 25), and a cell of the next screen follows the last at once
struct ZScene final
{
    NavGraph mNav;
    s32 mFrame = 0;
    ZCrossing mCross;
    std::vector<s32> mPath;
    s32 mCur = -1;

    // Covers 265..365 and 415..515 on the first screen and 1290..1390 on the second; the floor ends at 640 or goes on to 1640
    explicit ZScene(bool twoScreens = false, s32 goalX = 440, s32 startX = 340)
    {
        NavInput in;
        in.mIsAe = false;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mZBodyScale = 100;
        in.mLines.push_back(Line(240, 200, twoScreens ? 1640 : 640, 200, 0));
        for (const std::pair<s32, s32>& c : std::vector<std::pair<s32, s32>>{{265, 365}, {415, 515}, {1290, 1390}})
        {
            NavFeature rock = Feature(FeatureKind::eZCover, c.first, 140, c.second, 202);
            rock.mAnyScale = true;
            in.mFeatures.push_back(rock);
        }
        mNav.Build(in);
        mGoal = mNav.NodeAt(goalX, 200, false);
        Place(startX);
    }
    void Place(s32 x)
    {
        mCur = mNav.NodeAt(x, 200, false);
        mAbe = AbeState();
        mAbe.mValid = true;
        mAbe.mX = mNav.Nodes()[mCur].mX;
        mAbe.mY = 200;
        mAbe.mMove = Move::eIdle;
        mAbe.mOnGround = true;
    }
    static SligAt Slig(s32 x, bool left)
    {
        SligAt s;
        s.mX = x;
        s.mY = 150;
        s.mFacingLeft = left;
        s.mHalf = true;
        s.mZShoot = true;
        s.mMotion = 2;
        s.mBeatMin = 240;
        s.mBeatMax = 615;
        s.mPauseLeft = 30;
        s.mPauseRight = 30;
        s.mPauseLeftMax = 59;
        s.mPauseRightMax = 59;
        s.mZShootDelay = 15;
        s.mZShots = 5;
        s.mId = 1;
        return s;
    }
    ZCrossing::Answer Ask(const std::vector<SligAt>& sligs)
    {
        mAbe.mFrame = static_cast<u32>(mFrame++);
        mNav.FindPath(mCur, mGoal, [](const NavEdge& e) { return e.mCost; }, mPath);
        EXPECT_FALSE(mPath.empty()) << "cur " << mCur << " goal " << mGoal << " nodes " << mNav.Nodes().size();
        return mCross.Ask(mNav, mAbe, sligs, mPath, mCur);
    }
    // The way from a cell to a goal cell (default the scene's)
    std::vector<s32> PathFrom(s32 x, s32 goalX = -1)
    {
        std::vector<s32> way;
        mNav.FindPath(mNav.NodeAt(x, 200, false), goalX < 0 ? mGoal : mNav.NodeAt(goalX, 200, false), [](const NavEdge& e) { return e.mCost; }, way);
        return way;
    }
    s32 mGoal = -1;
    AbeState mAbe;
};

// The answers in cover are the walk on to the last stop before the open (no window for that); then the leg over the open is timed
static ZCrossing::Answer ZLegOverTheOpen(ZScene& scene, const std::vector<SligAt>& sligs)
{
    ZCrossing::Answer a = scene.Ask(sligs);
    for (s32 i = 0; i < 4 && a.mKind == ZCrossing::Kind::eGo && (a.mSay.empty() || a.mSay.rfind("ZCrossing: on in cover", 0) == 0); i++)
    {
        scene.Place(scene.mNav.Nodes()[a.mStop].mX);
        a = scene.Ask(sligs);
    }
    return a;
}

// The leg over the open from the cover at 340 to the one at 440: 365, 390 and 415 are in the open (his box is 22 and 23 either side)
static s32 ZFirstGo(f64 x, bool left, s32 motion, s32 frames)
{
    ZScene scene;
    for (s32 f = 0; f < frames; f++)
    {
        SligAt s = ZScene::Slig(static_cast<s32>(x), left);
        s.mMotion = motion;
        const ZCrossing::Answer a = scene.Ask({s});
        if (a.mKind == ZCrossing::Kind::eGo)
        {
            return f;
        }
        EXPECT_EQ(a.mKind, ZCrossing::Kind::eHold);
        x += left ? -1.45 : 1.45;
    }
    return -1;
}

TEST(BotZCross, HoldsUntilEveryPieceFitsAndGoesOnTheFirstFrameItDoes)
{
    // A Slig walking left towards the beat's end at 240, facing the leg's side: it looks at the leg until it is past it (x < 340), then
    // has 100 px to its end, the stand and the turn. The leg is a run of 30 frames: the first frame it cannot be back before is a go
    const s32 go = ZFirstGo(520, true, 2, 400);
    ASSERT_GT(go, 0);
    // (it is by then behind the leg)
    EXPECT_LT(520 - 1.45 * go, 345);
    // One that is near its end, behind the leg, is held for: it turns and looks again within the leg's time
    // (a delay of 1: its first bullet comes 7 frames after the sight, inside the leg's open stretch of some 20)
    SligAt atItsEnd = ZScene::Slig(240, true);
    atItsEnd.mMotion = 0;
    atItsEnd.mZShootDelay = 1;
    ZScene near;
    EXPECT_EQ(near.Ask({atItsEnd}).mKind, ZCrossing::Kind::eHold);
    ZScene far;
    SligAt farOff = ZScene::Slig(335, true);
    farOff.mZShootDelay = 1;
    EXPECT_EQ(far.Ask({farOff}).mKind, ZCrossing::Kind::eGo);
}

// A leg none of the Slig's beats leaves a window for is not failed: after one round of them it is the older tactic's (SligCycle's watching from cover), which has an answer
// (Scrabania's path 6, the leg 3662 -> 3562 into the well past the Slig of 3455..3639: held 4837 frames, failed, and back and forth between paths 4 and 6 for 33,000 frames).
TEST(BotZCross, NeverGoesAtBestAndHandsTheLegToTheOlderTacticAfterOneRound)
{
    ZScene scene;
    s32 holds = 0;
    ZCrossing::Kind last = ZCrossing::Kind::eHold;
    for (s32 f = 0; f < 3000; f++)
    {
        // A Slig that stands facing the leg for ever
        SligAt s = ZScene::Slig(450, true);
        s.mMotion = 0;
        const ZCrossing::Answer a = scene.Ask({s});
        last = a.mKind;
        ASSERT_NE(a.mKind, ZCrossing::Kind::eGo);
        ASSERT_NE(a.mKind, ZCrossing::Kind::eFail);
        if (a.mKind == ZCrossing::Kind::eNone)
        {
            break;
        }
        holds++;
    }
    EXPECT_EQ(last, ZCrossing::Kind::eNone);
    EXPECT_GE(holds, 300);
    EXPECT_LE(holds, 1100);
    // (and it stays the older tactic's while he stands there)
    SligAt s = ZScene::Slig(450, true);
    s.mMotion = 0;
    EXPECT_EQ(scene.Ask({s}).mKind, ZCrossing::Kind::eNone);
    EXPECT_EQ(scene.Ask({s}).mKind, ZCrossing::Kind::eNone);
}

TEST(BotZCross, ALegBegunIsFinishedWhateverTheSligsDoNext)
{
    ZScene scene;
    ZCrossing::Answer a = scene.Ask({ZScene::Slig(335, true)});
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eGo);
    const s32 stop = a.mStop;
    EXPECT_EQ(scene.mNav.Nodes()[stop].mX, 440);
    // One cell into the open, a Slig faces him: no stop, no turning back, the leg is on
    scene.Place(390);
    a = scene.Ask({ZScene::Slig(450, true)});
    EXPECT_EQ(a.mKind, ZCrossing::Kind::eGo);
    EXPECT_EQ(a.mStop, stop);
    // At the stop, 14 px short of its cell, the box out of the cover: still the leg's (the way goes on from it)
    scene.mGoal = scene.mNav.NodeAt(590, 200, false);
    scene.Place(440);
    scene.mAbe.mX = 426;
    a = scene.Ask({ZScene::Slig(450, true)});
    EXPECT_EQ(a.mKind, ZCrossing::Kind::eGo);
    // On its cell and at rest: the leg is over
    scene.mAbe.mX = 440;
    a = scene.Ask({ZScene::Slig(450, true)});
    EXPECT_TRUE(a.mSay.find("at rest at 440") != std::string::npos) << a.mSay;
    EXPECT_NE(a.mStop, stop);
}

// A step over the gap between two screens: AO puts whoever walks into the margin onto the next screen in the same frame
TEST(BotZCross, AStepOverTheGapBetweenScreensCostsOneCellNotItsPixels)
{
    // The measured leg: 4711 to 5360 is 649 px, and took one cell's time (4717 at +12, 5403 at +18). By its pixels it was 236 frames
    const std::vector<std::pair<s32, s32>> gaps = {{4711, 5360}};
    NavNode a;
    a.mX = 4711;
    NavNode b;
    b.mX = 5360;
    NavEdge walk;
    walk.mKind = EdgeKind::eWalk;
    EXPECT_EQ(ZCrossing::WalkedPx(4711, 5360, gaps), static_cast<s32>(ZCrossing::kCell));
    EXPECT_EQ(ZCrossing::WalkedPx(5360, 4711, gaps), static_cast<s32>(ZCrossing::kCell));
    EXPECT_LE(ZCrossing::EdgeFrames(walk, a, b, gaps), 15);
    EXPECT_GE(ZCrossing::EdgeFrames(walk, a, b, gaps), 9);
    // Without the gap it is the pixels
    EXPECT_GT(ZCrossing::EdgeFrames(walk, a, b, {}), 200);
    // The leg over two screens: from the cover at 490 over the open of both to the cover at 1330, 75 frames, not 300
    ZScene scene(true, 1330, 490);
    ZCrossing::Plan plan;
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, scene.PathFrom(490), scene.PathFrom(490).size() - 1, Gait::eWalk, ZCrossing::Gaps(scene.mNav), 0, plan));
    EXPECT_LE(plan.mFrames, 100);
    EXPECT_GE(plan.mFrames, 60);
    // Two pieces, one on each screen
    ASSERT_EQ(plan.mPieces.size(), 2u);
    EXPECT_EQ(plan.mPieces[0].mScreenLo, 0);
    EXPECT_EQ(plan.mPieces[1].mScreenLo, 1024);
    EXPECT_LT(plan.mPieces[0].mT1, plan.mPieces[1].mT1);
}

TEST(BotZCross, ASligMattersToAPieceOnlyOnItsOwnScreen)
{
    // The leg from 490 to 1330: a piece on each screen. One that looks at the second screen only (standing on it facing the leg) holds
    // the leg; the same one on the first screen's side of the leg's frames does not matter to the first screen's piece
    ZScene both(true, 1330, 490);
    SligAt onSecond = ZScene::Slig(1500, true);
    onSecond.mBeatMin = 1280;
    onSecond.mBeatMax = 1639;
    onSecond.mMotion = 0;
    onSecond.mZShootDelay = 1;
    const ZCrossing::Answer onSecondAnswer = ZLegOverTheOpen(both, {onSecond});
    EXPECT_EQ(onSecondAnswer.mKind, ZCrossing::Kind::eHold) << onSecondAnswer.mSay;
    // On the second screen, facing right at its far end, away from the leg: it turns after 6 + 9 frames and looks at the second piece,
    // which is over (he is in the cover of the second screen) before the burst's first bullet, 21 frames after the sight
    ZScene away(true, 1330, 490);
    SligAt gone = ZScene::Slig(1630, false);
    gone.mBeatMin = 1280;
    gone.mBeatMax = 1639;
    const ZCrossing::Answer goneAnswer = ZLegOverTheOpen(away, {gone});
    EXPECT_EQ(goneAnswer.mKind, ZCrossing::Kind::eGo) << goneAnswer.mSay;
}

TEST(BotZWindow, ASligCanBeLateByItsPausesAndItsSpeed)
{
    const ZWindow::Params p = ZWindow::ParamsFor(false);
    // Standing at its left end 7350, back to the leg (facing left), seen to begin its stand, the least stand seen of it 10: at its fastest
    // it turns at 10 + 9 and looks at the leg at 19. A piece that begins at 25 is one it may be looking at: it can be 29 late
    ZWindow::Slig s = ZSligOnABeat(7350, true, ZWindow::Phase::eStand);
    s.mLeastStand = 10;
    s.mStoodFor = 0;
    s.mPauseLeftMax = 59;
    s.mPauseRightMax = 59;
    ZWindow::Piece piece;
    piece.mXa = 7500;
    piece.mXb = 7800;
    piece.mScreenLo = 7000;
    piece.mScreenHi = 8000;
    piece.mT0 = 0;
    piece.mT1 = 8;
    // (the leg is over, with the margin, before the earliest it can look: 19 frames)
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    piece.mT0 = 25;
    piece.mT1 = 40;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    // With the pause read (AE's timer, 20 left) nothing is late: it looks from 29 to 32
    s.mPauseLeftNow = 20;
    piece.mT0 = 0;
    piece.mT1 = 15;
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    piece.mT1 = 40;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    // A pause that is fixed (most = least): the same, and still not within the margin of 19
    s.mPauseLeftNow = -1;
    s.mPauseLeftMax = 30;
    piece.mT0 = 0;
    piece.mT1 = 8;
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    // A piece wholly after it has walked off on its screen's far side: 100 px of walk is more than the piece's time. Not a window of
    // its own: nothing is asked of a piece the Slig is not on the screen of
    // One that has walked off by the time the piece begins at its fastest, facing away: on its screen's first cells facing right,
    // looking at his x of 1292 for 14 frames, a piece from frame 48 is not one it looks at; nor with the 4 % and 2 and a pause
    ZWindow::Piece late = piece;
    late.mXa = 1254;
    late.mXb = 1331;
    late.mScreenLo = 1024;
    late.mScreenHi = 2047;
    late.mT0 = 48;
    late.mT1 = 85;
    ZWindow::Slig passing = ZSligOnABeat(1270, false, ZWindow::Phase::eWalk);
    passing.mLeftEnd = 1280;
    passing.mRightEnd = 1639;
    EXPECT_FALSE(ZWindow::MayHit(passing, {late}, p, 0, 1));
    late.mT0 = 5;
    EXPECT_TRUE(ZWindow::MayHit(passing, {late}, p, 0, 1));
    ZWindow::Slig other = ZSligOnABeat(1500, false, ZWindow::Phase::eWalk);
    other.mLeftEnd = 1280;
    other.mRightEnd = 1639;
    EXPECT_FALSE(ZWindow::MayHit(other, {piece}, p, 0, 1));
}

TEST(BotZWindow, ABurstFindsHimOnlyIfHeIsInTheOpenAtOneOfItsBullets)
{
    const ZWindow::Params p = ZWindow::ParamsFor(false);
    // A Slig at 7600 walking right on a beat 7350..7850, looking at the leg now: it sees him at once, the bullets come at 15 + 6 + 2k
    ZWindow::Slig s = ZSligOnABeat(7600, false, ZWindow::Phase::eWalk);
    ZWindow::Piece piece;
    piece.mXa = 7650;
    piece.mXb = 7750;
    piece.mScreenLo = 7000;
    piece.mScreenHi = 8000;
    piece.mT0 = 0;
    piece.mT1 = 20;
    // In the open for 20 frames: the first bullet is at 21, after he is covered
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 15, 5));
    // 22 frames: at 21 he is out still
    piece.mT1 = 22;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece}, p, 15, 5));
    // The same Slig with a delay of 8 (the ledge Slig's): the first bullet at 14
    piece.mT1 = 16;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece}, p, 8, 5));
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 15, 5));
    // A sight is in the open and the bullets come after he is covered and out again: the second piece, on another screen, is not shot at
    ZWindow::Piece other = piece;
    other.mScreenLo = 8000;
    other.mScreenHi = 9000;
    other.mT0 = 30;
    other.mT1 = 50;
    piece.mT1 = 10;
    EXPECT_FALSE(ZWindow::MayHit(s, {piece, other}, p, 15, 5));
    // ... on its own screen again while the burst runs: shot at
    other.mScreenLo = 7000;
    other.mScreenHi = 8000;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece, other}, p, 15, 5));
    // A Slig whose state is not known looks at him wherever he is in the open; one in its shoot motion has its bullets still to come
    ZWindow::Slig word = ZSligOnABeat(7600, false, ZWindow::Phase::eOther);
    EXPECT_TRUE(ZWindow::MayHit(word, {piece}, p, 15, 5));
    ZWindow::Slig shoot = ZSligOnABeat(7600, false, ZWindow::Phase::eShoot);
    EXPECT_TRUE(ZWindow::MayHit(shoot, {piece}, p, 15, 5));
}

TEST(BotZCross, TheStandingBoxIsNotScaledTwice)
{
    // AO's body scale is 1.7 of the half-size box: NavGraph::ZCovered scales what it is given. His standing box is 22 and 23 in game px:
    // a cover 6727..6854 has his whole box at 6759 (6737..6782) and not at 6745 (6723)
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mZBodyScale = 170;
    in.mLines.push_back(Line(6400, 306, 7000, 306, 0));
    NavFeature cover = Feature(FeatureKind::eZCover, 6727, 220, 6854, 320);
    cover.mAnyScale = true;
    in.mFeatures.push_back(cover);
    NavGraph nav;
    nav.Build(in);
    EXPECT_TRUE(ZCrossing::StandingCovered(nav, 6759, 306));
    EXPECT_TRUE(ZCrossing::StandingCovered(nav, 6749, 306));
    EXPECT_FALSE(ZCrossing::StandingCovered(nav, 6745, 306));
    EXPECT_TRUE(ZCrossing::StandingCovered(nav, 6831, 306));
    EXPECT_FALSE(ZCrossing::StandingCovered(nav, 6834, 306));
}

TEST(BotZCross, TheFastestGaitFirstAtRestOnTheCellAndTheWalkWhereARunHasNoRoom)
{
    // 340 to 440 is 100 px: the pilot walks a leg under 125 px (Kinematics::RunFromPx), so a walk, gone straight to the cell
    ZScene scene;
    ZCrossing::Answer a = scene.Ask({ZScene::Slig(335, true)});
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eGo);
    EXPECT_TRUE(a.mDirect);
    EXPECT_EQ(a.mGait, Gait::eWalk);
    EXPECT_EQ(scene.mNav.Nodes()[a.mStop].mX, 440);
    // Two cells (50) is no room for a run's stop: the plan has no run, and a walk
    const std::vector<s32> two = scene.PathFrom(340, 390);
    ZCrossing::Plan plan;
    EXPECT_FALSE(ZCrossing::PlanLeg(scene.mNav, two, two.size() - 1, Gait::eRun, {}, 0, plan));
    EXPECT_TRUE(ZCrossing::PlanLeg(scene.mNav, two, two.size() - 1, Gait::eWalk, {}, 0, plan));
    // The run's frames: 3, 6.24 px a frame to 56 short, and the stop's walk (20): well under the walk's
    const std::vector<s32> leg = scene.PathFrom(340, 440);
    ZCrossing::Plan run;
    ZCrossing::Plan walk;
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, leg, leg.size() - 1, Gait::eRun, {}, 0, run));
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, leg, leg.size() - 1, Gait::eWalk, {}, 0, walk));
    EXPECT_LT(run.mFrames, walk.mFrames);
    EXPECT_TRUE(run.mDirect);
}

TEST(BotZCross, TheWalkWhereTheRunIsSeenAndNeitherPasses)
{
    // A Slig that looks at the leg for all of a run's frames and a walk's alike: neither, never "at best"
    ZScene scene;
    SligAt looks = ZScene::Slig(450, true);
    looks.mMotion = 0;
    EXPECT_EQ(scene.Ask({looks}).mKind, ZCrossing::Kind::eHold);
}

TEST(BotZCross, WorkInTheOpenIsPartOfTheLegAndTheWayBack)
{
    // The goal in the open (390, between the covers), a task that works there for 72 frames: the leg is the way out, the work and the way
    // back as one piece, longer than the way out alone
    ZScene scene(false, 390, 340);
    const std::vector<s32> out = scene.PathFrom(340, 390);
    ZCrossing::Plan plain;
    ZCrossing::Plan worked;
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, out, out.size() - 1, Gait::eWalk, {}, 0, plain));
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, out, out.size() - 1, Gait::eWalk, {}, 72, worked));
    ASSERT_EQ(plain.mPieces.size(), 1u);
    ASSERT_EQ(worked.mPieces.size(), 1u);
    EXPECT_GE(worked.mPieces[0].mT1 - plain.mPieces[0].mT1, 72);
    // A Slig that looks at it in the 100th frame, after the way out and the work (some 30 + 72): held for with the work, not without it
    EXPECT_EQ(plain.mPieces[0].mScreenLo, worked.mPieces[0].mScreenLo);
}

TEST(BotZCross, ASligNotYetMadeCountsOnlyToPiecesOnItsScreens)
{
    // A Slig of the map that is not in the world yet (its screen has not been shown): nothing of it is known, so a piece on a screen its
    // beat reaches is not passed on a guess; one on a screen it cannot reach is not its business
    ZScene scene(true, 1330, 490);
    SligAt later = ZScene::Slig(1630, false);
    later.mBeatMin = 1280;
    later.mBeatMax = 1639;
    later.mSeen = false;
    const ZCrossing::Answer laterAnswer = ZLegOverTheOpen(scene, {later});
    // (it starts as the map has it, facing right, away from the leg: nothing to wait for, and it is never held for)
    EXPECT_NE(laterAnswer.mKind, ZCrossing::Kind::eHold) << laterAnswer.mSay;
    ZScene first;
    SligAt farAway = ZScene::Slig(1630, false);
    farAway.mBeatMin = 1280;
    farAway.mBeatMax = 1639;
    farAway.mSeen = false;
    EXPECT_NE(first.Ask({farAway}).mKind, ZCrossing::Kind::eHold);
}

TEST(BotZCross, AScreenOfNoSligIsAStopAndOneTheyWalkIsNot)
{
    // From the cover at 440 on the first screen to the cover at 1340 on the second. A Slig stood facing the leg on the first screen
    SligAt first = ZScene::Slig(300, false);
    first.mMotion = 0;
    // Beats over both screens: the cells of the second are open too, the leg goes on to the cover of the second
    ZScene both(true, 1340, 440);
    SligAt wide = first;
    wide.mBeatMax = 1639;
    ZCrossing::Answer a = ZLegOverTheOpen(both, {wide});
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eHold) << a.mSay;
    EXPECT_NE(a.mSay.find("->1314"), std::string::npos) << a.mSay;
    // A beat that stays on the first screen: the second is no one's, its cells are stops, and the leg ends on the first of them
    ZScene one(true, 1340, 440);
    s32 firstCell = 1 << 28;
    for (const NavNode& n : one.mNav.Nodes())
    {
        if (n.mX >= 1024)
        {
            firstCell = std::min(firstCell, n.mX);
        }
    }
    a = ZLegOverTheOpen(one, {first});
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eHold);
    EXPECT_NE(a.mSay.find("->" + std::to_string(firstCell)), std::string::npos) << a.mSay;
}

// A cover cell whose standing box overlaps the box of a z-shooter at the place it turns is no stop: standing there he pins it (its turn is undone while
// the boxes overlap, Slig.cpp Brain_Turning), so no go from there is certain. Scrabanian Temple 3: 1514 under the Slig that turns at 1490, 1539 is the stop.
TEST(BotZCross, ACoverCellOverlappingASligAtItsTurnIsNoStop)
{
    // The same Slig walking left towards the leg, its beat 240..615: from the cover cell 340 the leg is held for
    SligAt walking = ZScene::Slig(520, true);
    ZScene free;
    EXPECT_EQ(free.Ask({walking}).mKind, ZCrossing::Kind::eHold);
    // Its beat 300..615 turns at 314, where the standing box at 340 (318..363) meets it: 340 is no stop, and the way out of it is gone at once
    SligAt pinned = walking;
    pinned.mBeatMin = 300;
    ZScene scene;
    const ZCrossing::Answer a = scene.Ask({pinned});
    EXPECT_EQ(a.mKind, ZCrossing::Kind::eGo) << a.mSay;
    EXPECT_NE(a.mSay.find("out of the open at 340"), std::string::npos) << a.mSay;
}

// Rule 16 (research/bgsligs_plan.md 9c): a burst pending from his last sight in the open counts in every go until it is over (its delay + 6 + 2 per shot).
// Scrabanian Temple 3's well: stood in the open at 615 as #4006 turned, the leg 515 -> 415 "no burst can find him" counted sights from its own start, and
// the last bullet of the old sight hit him on it.
TEST(BotZCross, AGoWaitsForTheBurstOfHisLastSightInTheOpen)
{
    SligAt far = ZScene::Slig(335, true);
    far.mZShootDelay = 1;
    far.mZShots = 3;
    // (from the cover at 340: the leg 340 -> 440 goes at once)
    ZScene fresh;
    fresh.Place(340);
    EXPECT_EQ(fresh.Ask({far}).mKind, ZCrossing::Kind::eGo);
    ZScene scene;
    // (in the open at 390, between the covers: the Ask notes where he stands)
    scene.Place(390);
    scene.Ask({far});
    // (the leg that answer began is over: he is back in the cover)
    scene.mCross.Reset();
    scene.Place(340);
    // (the burst of that sight: 1 + 6 + 2 * 3 frames and a margin: held within, gone after)
    EXPECT_EQ(scene.Ask({far}).mKind, ZCrossing::Kind::eHold);
    s32 holds = 0;
    ZCrossing::Kind last = ZCrossing::Kind::eHold;
    for (s32 f = 0; f < 60 && last == ZCrossing::Kind::eHold; f++)
    {
        last = scene.Ask({far}).mKind;
        holds += last == ZCrossing::Kind::eHold ? 1 : 0;
    }
    EXPECT_EQ(last, ZCrossing::Kind::eGo);
    EXPECT_LT(holds, 30);
}

// A Slig of the map not made yet (its screen is not loaded): it is made as the screen loads and cannot have looked before, so a leg that is open on its
// screen for fewer frames than its wait to shoot passes, a longer one is held for (Scrabanian Temple 3's #4006, delay 60, whose screen is entered by a
// run of 20 open frames)
TEST(BotZCross, ASligNotMadeYetIsSimulatedFromItsMapStateAndNeverHeldFor)
{
    // A Slig of the map not made yet, facing the leg: its sight at the first frame of the leg on its screen, its bullets at sight + delay + 6 + 2 per shot.
    // A leg open there for fewer frames than that goes; one it can shoot is failed at once (nothing he waits for changes it), never held.
    SligAt later = ZScene::Slig(1630, true);
    later.mBeatMin = 1280;
    later.mBeatMax = 1639;
    later.mSeen = false;
    later.mZShootDelay = 400;
    later.mZShots = 5;
    ZScene scene(true, 1330, 490);
    EXPECT_NE(ZLegOverTheOpen(scene, {later}).mKind, ZCrossing::Kind::eHold);
    later.mZShootDelay = 8;
    ZScene again(true, 1330, 490);
    const ZCrossing::Answer a = ZLegOverTheOpen(again, {later});
    EXPECT_NE(a.mKind, ZCrossing::Kind::eHold) << a.mSay;
}

// A Slig not made yet is made standing at its end of the beat, facing away from him: out its first pause and the least stand of that end (its TLV's), then the turn,
// its look and its delay, before a bullet. Paramonia 2's leg 2663 -> 3437 past the Slig of 3595 (bounds 3570/3595, delay 30) is walked in every full game.
TEST(BotZCross, ASligNotMadeYetFacingAwayStandsOutItsPauseBeforeItLooks)
{
    SligAt born = ZScene::Slig(1630, false);
    born.mBeatMin = 1280;
    born.mBeatMax = 1630;
    born.mSeen = false;
    born.mZShootDelay = 8;
    born.mZShots = 1;
    born.mFirstPause = 0;
    born.mPauseRight = 0;
    ZScene none(true, 1330, 490);
    EXPECT_EQ(ZLegOverTheOpen(none, {born}).mKind, ZCrossing::Kind::eFail);
    born.mPauseRight = 30;
    ZScene paused(true, 1330, 490);
    const ZCrossing::Answer a = ZLegOverTheOpen(paused, {born});
    EXPECT_NE(a.mKind, ZCrossing::Kind::eFail) << a.mSay;
}

// What a Slig not made yet does depends on how its TLV starts it. The one that chases and disappears (Brain_ChaseAndDisappear: Paramonia 2's, 3595,245, the only one in AO)
// looks at nothing and shoots nothing: it is no Slig of the world. One that listens stands where it is and looks at once, with no pause and no turn.
TEST(BotZCross, ASligNotMadeYetThatChasesAndDisappearsIsNoThreat)
{
    World world;
    Entity e;
    e.mKind = EntityKind::eSlig;
    e.mHalf = true;
    e.mX1 = 3583;
    e.mX2 = 3607;
    e.mY2 = 245;
    e.mInputs[7] = 1;
    e.mInputs[4] = 3000 + 5;
    e.mBeatMin = 3570;
    e.mBeatMax = 3595;
    e.mSligStart = SligStart::ePatrol;
    world.mEntities.push_back(e);
    EXPECT_EQ(world.Threats().size(), 1u);
    world.mEntities[0].mSligStart = SligStart::eChaseAndDisappear;
    EXPECT_EQ(world.Threats().size(), 0u);
}

TEST(BotZCross, ASligNotMadeYetThatListensLooksAtOnceWithNoPause)
{
    SligAt born = ZScene::Slig(1630, false);
    born.mBeatMin = 1280;
    born.mBeatMax = 1630;
    born.mSeen = false;
    born.mZShootDelay = 8;
    born.mZShots = 1;
    born.mPauseLeft = 0;
    born.mPauseRight = 0;
    // (a patrol facing away, at its end, with no pause turns at once and looks along the leg: the leg is refused)
    ZScene patrol(true, 1330, 490);
    EXPECT_EQ(ZLegOverTheOpen(patrol, {born}).mKind, ZCrossing::Kind::eFail);
    // (one that listens never turns from the way it faces: facing away it looks at nothing, the leg goes)
    born.mListens = true;
    ZScene listens(true, 1330, 490);
    const ZCrossing::Answer a = ZLegOverTheOpen(listens, {born});
    EXPECT_NE(a.mKind, ZCrossing::Kind::eFail) << a.mSay;
    // (and facing the leg it looks at once, whatever pauses it has)
    born.mFacingLeft = true;
    born.mPauseLeft = 60;
    ZScene facing(true, 1330, 490);
    EXPECT_EQ(ZLegOverTheOpen(facing, {born}).mKind, ZCrossing::Kind::eFail);
}

// Rupture Farms return's path 11, Lever#2004 (2327..2400 over the floor of 316, sw 114, a spawner of 99 Slogs at 2648 to its right): the Slig#2014 taken over on the floor above it (2313,215)
// has no end of the lever to stand at there: the cell chosen was one of ITS floor in the lever's x range, and it stood there for 2000 frames. From the lever's own floor it is the end away
// from the kennel (the left one, facing right).
TEST(BotClearSlig, TheEndOfALeverFromTheKennelIsOneOfTheLeversOwnFloor)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2250, 215, 2450, 215, 0));
    in.mLines.push_back(Line(2300, 316, 2700, 316, 0));
    NavGraph g;
    g.Build(in);
    const Entity lever = MakeEntity(EntityKind::eLever, 2004, 2327, 300, 2400, 337);
    const s32 above = g.NodeAt(2313, 215, false);
    const s32 below = g.NodeAt(2338, 316, false);
    ASSERT_GE(above, 0);
    ASSERT_GE(below, 0);
    const std::function<bool(s32)> reach = [](s32) { return true; };
    EXPECT_EQ(ClearSligTask::KennelStand(g, lever, above, false, 1, reach), -1);
    const s32 end = ClearSligTask::KennelStand(g, lever, below, false, 1, reach);
    ASSERT_GE(end, 0);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(end)].mY, 316);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(end)].mX, 2338);
    // (kennel on the left: the right end)
    const s32 right = ClearSligTask::KennelStand(g, lever, below, false, -1, reach);
    ASSERT_GE(right, 0);
    EXPECT_GT(g.Nodes()[static_cast<std::size_t>(right)].mX, 2363);
    // (the wall of 2338: the far end is not one it can get to: none, and the near end is the old way's)
    const std::function<bool(s32)> pastTheWall = [&g](s32 cell) { return g.Nodes()[static_cast<std::size_t>(cell)].mX > 2338; };
    EXPECT_EQ(ClearSligTask::KennelStand(g, lever, below, false, 1, pastTheWall), -1);
}

TEST(BotZCross, AChaseAndDisappearSligNotMadeYetIsNoWayOverHisLeg)
{
    World world;
    Entity e;
    e.mKind = EntityKind::eSlig;
    e.mHalf = true;
    e.mX1 = 1618;
    e.mX2 = 1642;
    e.mY2 = 150;
    e.mInputs[7] = 1;
    // (delay 8 here: ZScene's open stretch on the Slig's screen is 43 frames, the real leg's 46 with the real delay 30 and a pause of 0 is the same case)
    e.mInputs[4] = 8 * 100 + 3;
    e.mBeatMin = 1605;
    e.mBeatMax = 1630;
    e.mOp = 0;
    e.mSligStart = SligStart::ePatrol;
    world.mEntities.push_back(e);
    ZScene patrol(true, 1330, 490);
    EXPECT_EQ(ZLegOverTheOpen(patrol, world.Threats()).mKind, ZCrossing::Kind::eFail);
    world.mEntities[0].mSligStart = SligStart::eChaseAndDisappear;
    ZScene ender(true, 1330, 490);
    const ZCrossing::Answer a = ZLegOverTheOpen(ender, world.Threats());
    EXPECT_NE(a.mKind, ZCrossing::Kind::eFail) << a.mSay;
    EXPECT_NE(a.mKind, ZCrossing::Kind::eHold) << a.mSay;
}

TEST(BotZCross, ASligNotMadeYetOnTheScreenOfALegsRestIsKnownFromTheMap)
{
    World world;
    Entity e;
    e.mKind = EntityKind::eSlig;
    e.mHalf = true;
    e.mX1 = 548;
    e.mX2 = 572;
    e.mY2 = 150;
    e.mId = 4006;
    e.mInputs[7] = 1;
    e.mInputs[4] = 60 * 100 + 7;
    e.mBeatMin = 520;
    e.mBeatMax = 700;
    e.mSligStart = SligStart::ePatrol;
    world.mEntities.push_back(e);
    ZScene scene;
    const s32 rest = scene.mNav.NodeAt(615, 200, false);
    ASSERT_GE(rest, 0);
    const std::vector<SligAt> sligs = world.Threats();
    ASSERT_EQ(sligs.size(), 1u);
    EXPECT_TRUE(sligs[0].mZShoot);
    EXPECT_FALSE(ZCrossing::IsStop(scene.mNav, ZCrossing::Shooters(scene.mNav, sligs, nullptr), scene.mNav.Nodes()[static_cast<std::size_t>(rest)]));
    // (none known: any open cell is a stop, as it was)
    EXPECT_TRUE(ZCrossing::IsStop(scene.mNav, ZCrossing::Shooters(scene.mNav, {}, nullptr), scene.mNav.Nodes()[static_cast<std::size_t>(rest)]));
}

TEST(BotZCross, ALegsStopIsACoveredCellWhateverTheSligDoes)
{
    for (const bool left : {false, true})
    {
        ZScene scene;
        const SligAt s = ZScene::Slig(520, left);
        SligAt walker = s;
        ZCrossing::Answer a = scene.Ask({walker});
        for (s32 f = 0; f < 600 && a.mKind == ZCrossing::Kind::eHold; f++)
        {
            walker.mX += left ? -1 : 1;
            walker.mX = std::clamp(walker.mX, 240, 615);
            a = scene.Ask({walker});
        }
        ASSERT_EQ(a.mKind, ZCrossing::Kind::eGo) << a.mSay;
        ASSERT_GE(a.mStop, 0);
        const std::vector<SligAt> sligs = {s};
        EXPECT_TRUE(ZCrossing::IsStop(scene.mNav, ZCrossing::Shooters(scene.mNav, sligs, nullptr), scene.mNav.Nodes()[static_cast<std::size_t>(a.mStop)])) << "stop at " << scene.mNav.Nodes()[static_cast<std::size_t>(a.mStop)].mX;
    }
}

TEST(BotClearSlig, TheSideOfALeverIsTheOneWhatItLetsOutComesFrom)
{
    World world;
    const Entity lever = MakeEntity(EntityKind::eLever, 4009, 409, 1150, 447, 1206);
    world.mSlogSpawners.push_back({335, 1205, 203, 12});
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), -1);
    // (spent)
    world.mSlogSpawnersSpent.push_back(true);
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 0);
    world.mSlogSpawnersSpent.clear();
    // (on another floor, or a single Slog)
    world.mSlogSpawners[0] = {335, 1000, 203, 12};
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 0);
    world.mSlogSpawners[0] = {335, 1205, 203, 1};
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 0);
    // (one each side: either end)
    world.mSlogSpawners[0] = {335, 1205, 203, 12};
    world.mSlogSpawners.push_back({600, 1205, 203, 12});
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 0);
    // (only on the right)
    world.mSlogSpawners.erase(world.mSlogSpawners.begin());
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 1);
}

// The one test of a stand under Sligs of the background (ZCrossing::IsStop) is the lure's too: a cell in a cover that pins no shooter, or on a screen none
// reaches. The Scrabanian Temple's path 3 (the `any` profile): "Lure Slig#3004 off its screen from 1514,1176" stood on the cell whose box meets the Slig#3010
// where it turns, 16 to 18 deaths; 1539 is the stop.
TEST(BotZCross, ALuresCellUnderAShooterIsAStop)
{
    ZScene scene;
    World world;
    SligAt s = ZScene::Slig(520, true);
    world.mSligs.push_back(s);
    const s32 cover = scene.mNav.NodeAt(340, 200, false);
    const s32 open = scene.mNav.NodeAt(390, 200, false);
    ASSERT_GE(cover, 0);
    ASSERT_GE(open, 0);
    EXPECT_TRUE(Domain::LureCellOk(scene.mNav, world, cover));
    EXPECT_FALSE(Domain::LureCellOk(scene.mNav, world, open));
    // (in every profile)
    EXPECT_FALSE(Domain::LureCellOk(scene.mNav, world, open));
    // (a shooter whose beat turns where his box in the cover meets it: the cover is no stand)
    world.mSligs[0].mBeatMin = 326;
    world.mSligs[0].mY = 200;
    EXPECT_FALSE(Domain::LureCellOk(scene.mNav, world, cover));
    // (none: any cell)
    world.mSligs.clear();
    EXPECT_TRUE(Domain::LureCellOk(scene.mNav, world, open));
}

TEST(BotZCross, TheLeastStandIsTheLeastSeenAndNothingUntilOneIs)
{
    // A Slig that walks to its end, stands that many frames in motion 0 and turns: AO's m3.trace stood 22, 18 and 25 for pauses of
    // 30..59, AE's Barracks 10 (30 fixed) 21..22 and 11..13. The data's figure is not used
    ZScene scene;
    const SligAt probe = ZScene::Slig(615, false);
    EXPECT_EQ(scene.mCross.LeastStand(probe, 0), 0);
    for (const s32 stand : {22, 18, 25})
    {
        SligAt s = ZScene::Slig(612, false);
        for (s32 f = 0; f < 5; f++)
        {
            s.mMotion = 2;
            scene.Ask({s});
        }
        s.mX = 615;
        for (s32 f = 0; f < stand; f++)
        {
            s.mMotion = 0;
            scene.Ask({s});
        }
        s.mMotion = 5;
        scene.Ask({s});
        EXPECT_EQ(scene.mCross.LeastStand(probe, 0), stand == 22 ? 22 : 18);
    }
    EXPECT_EQ(scene.mCross.LeastStand(probe, 0), 18);
}

TEST(BotZCross, NoSligNoBusiness)
{
    ZScene scene;
    EXPECT_EQ(scene.Ask({}).mKind, ZCrossing::Kind::eNone);
    SligAt asleep = ZScene::Slig(450, true);
    asleep.mAsleep = true;
    EXPECT_EQ(scene.Ask({asleep}).mKind, ZCrossing::Kind::eNone);
    // One behind a z cover itself never shoots (Brain_Idle: !IsInZCover(this)): the ledge Slig of Scrabanian Temple 1 is none to wait for
    SligAt covered = ZScene::Slig(450, true);
    covered.mSelfCover = true;
    covered.mMotion = 0;
    covered.mY = 200;
    covered.mBeatMin = 450;
    covered.mBeatMax = 470;
    EXPECT_EQ(scene.Ask({covered}).mKind, ZCrossing::Kind::eNone);
    // (one that walks out of its cover along a wide beat is a shooter still)
    covered.mBeatMin = 240;
    covered.mBeatMax = 615;
    EXPECT_NE(ZScene().Ask({covered}).mKind, ZCrossing::Kind::eNone);
}

// ---- The ledge Slig of Scrabanian Temple 1 over cam 3: the numbers of research/bgsligs_plan.md 8d (his run from 6609 under it) ----
// AO's floor of cam 3 is the cells 6384..6759 of a line at 306, cam 4's from 7408 on a line at 309; the covers of the path's data.
struct ZLedge final
{
    NavGraph mNav;
    ZCrossing mCross;
    s32 mFrame = 0;
    std::vector<s32> mPath;
    s32 mCur = -1;
    s32 mGoal = -1;
    AbeState mAbe;

    ZLedge()
    {
        NavInput in;
        in.mIsAe = false;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mZBodyScale = 170;
        in.mLines.push_back(Line(6285, 306, 6912, 306, 0));
        in.mLines.push_back(Line(7292, 309, 7934, 309, 0));
        for (const std::array<s32, 4>& c : std::vector<std::array<s32, 4>>{{6522, 186, 6649, 349}, {6727, 220, 6854, 320}, {7371, 231, 7472, 316}})
        {
            NavFeature rock = Feature(FeatureKind::eZCover, c[0], c[1], c[2], c[3]);
            rock.mAnyScale = true;
            in.mFeatures.push_back(rock);
        }
        mNav.Build(in);
        mGoal = mNav.NodeAt(7608, 309, false);
        mCur = mNav.NodeAt(6609, 306, false);
        mAbe.mValid = true;
        mAbe.mX = 6609;
        mAbe.mY = 306;
        mAbe.mMove = Move::eIdle;
        mAbe.mOnGround = true;
    }
    // The ledge Slig (6701,176, beat 6685..6710, a delay of 8 and five shots) in a motion, facing a way
    static SligAt Ledge(bool left, s32 motion)
    {
        SligAt s;
        s.mX = 6701;
        s.mY = 176;
        s.mFacingLeft = left;
        s.mHalf = true;
        s.mZShoot = true;
        s.mMotion = motion;
        s.mBeatMin = 6685;
        s.mBeatMax = 6710;
        s.mPauseLeft = 30;
        s.mPauseRight = 30;
        s.mPauseLeftMax = 59;
        s.mPauseRightMax = 59;
        s.mZShootDelay = 8;
        s.mZShots = 5;
        s.mId = 2;
        return s;
    }
    ZCrossing::Answer Ask(const std::vector<SligAt>& sligs)
    {
        mAbe.mFrame = static_cast<u32>(mFrame++);
        mNav.FindPath(mCur, mGoal, [](const NavEdge& e) { return e.mCost; }, mPath);
        EXPECT_FALSE(mPath.empty());
        return mCross.Ask(mNav, mAbe, sligs, mPath, mCur);
    }
    // The Slig seen for these frames in a motion, the answers dropped (nothing is begun: the leg is not played)
    void See(bool left, s32 motion, s32 frames)
    {
        for (s32 f = 0; f < frames; f++)
        {
            Ask({Ledge(left, motion)});
            mCross.Reset();
        }
    }
    // It was seen to walk to its end, stand 30 frames, turn: the least stand seen is 30. Then it walks off, stands facing the way given for
    // the frames given
    void Lap(bool facingLeftNow, s32 stoodFor)
    {
        See(false, 2, 3);
        See(false, 0, 30);
        See(false, 5, 9);
        See(true, 2, 3);
        See(true, 0, 30);
        See(true, 5, 9);
        See(facingLeftNow, 2, 3);
        See(facingLeftNow, 0, stoodFor);
    }
};

TEST(BotZCross, UnderTheLedgeSligFacingRightGoesAndFacingLeftWaits)
{
    // Facing right, 5 frames into its stand (of at least 30): it cannot see him until he is past it and turns after the least stand: the
    // run from 6609 is in the open, past it and in the next cover before its first bullet at sight + 14
    ZLedge right;
    right.Lap(false, 5);
    const ZCrossing::Answer a = right.Ask({ZLedge::Ledge(false, 0)});
    EXPECT_EQ(a.mKind, ZCrossing::Kind::eGo) << a.mSay;
    EXPECT_EQ(a.mGait, Gait::eRun) << a.mSay;
    // Facing left it sees him at once: bullets at 14, 16 .. in the open, aimed 76, 60 behind him and then 44, 28: the fourth would be 2 px
    // off his box. Not a rule that goes: it waits for the other way
    ZLedge left;
    left.Lap(true, 5);
    const ZCrossing::Answer b = left.Ask({ZLedge::Ledge(true, 0)});
    EXPECT_EQ(b.mKind, ZCrossing::Kind::eHold) << b.mSay;
}

TEST(BotZCross, AHeldLegIsKeptUntilPlayedOrFailed)
{
    // A Slig that looks at the leg for ever, and a planner that offers another way each frame (two goals, the same stop between them):
    // the way held for is not changed under the hold: one "hold" line, never two plans taking turns
    ZScene scene(false, 440, 340);
    s32 holdLines = 0;
    std::string last;
    for (s32 f = 0; f < 60; f++)
    {
        scene.mGoal = scene.mNav.NodeAt(f % 2 == 0 ? 440 : 590, 200, false);
        SligAt s = ZScene::Slig(450, true);
        s.mMotion = 0;
        s.mZShootDelay = 1;
        const ZCrossing::Answer a = scene.Ask({s});
        ASSERT_EQ(a.mKind, ZCrossing::Kind::eHold) << a.mSay;
        if (a.mSay.find("hold for") != std::string::npos)
        {
            holdLines++;
            last = a.mSay;
        }
    }
    EXPECT_EQ(holdLines, 1) << last;
}

TEST(BotZCross, AWalkOverAGapIsAimedAtTheWalkedPxNotTheStopsCell)
{
    const std::vector<std::pair<s32, s32>> gaps = {{7792, 8432}};
    const s32 aim = ZCrossing::AimOf(7733, 8457, Gait::eWalk, true, gaps);
    EXPECT_EQ(aim, 7733 + ZCrossing::WalkedPx(7733, 8457, gaps));
    EXPECT_LT(aim, 8457 - 500);
    // Not over a gap, a run, or a way that is not direct: the cell itself
    EXPECT_EQ(ZCrossing::AimOf(7733, 7783, Gait::eWalk, true, gaps), 7783);
    EXPECT_EQ(ZCrossing::AimOf(7733, 8457, Gait::eRun, true, gaps), 8457);
    EXPECT_EQ(ZCrossing::AimOf(7733, 8457, Gait::eWalk, false, gaps), 8457);
    // The way back
    EXPECT_GT(ZCrossing::AimOf(8457, 7733, Gait::eWalk, true, gaps), 7733 + 500);
}

TEST(BotZCross, ARunOverTheGapBetweenScreensIsTimedByTheCellAndBeatsTheWalk)
{
    ZScene scene(true, 1330, 490);
    const std::vector<s32> way = scene.PathFrom(490);
    const std::vector<std::pair<s32, s32>> gaps = ZCrossing::Gaps(scene.mNav);
    ZCrossing::Plan walk;
    ZCrossing::Plan run;
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, way, way.size() - 1, Gait::eWalk, gaps, 0, walk));
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, way, way.size() - 1, Gait::eRun, gaps, 0, run));
    EXPECT_LT(run.mFrames, walk.mFrames);
    EXPECT_LE(run.mFrames, 100);
}

// AO save_all: the wait under a hoist (ClimbSortieWaits) is for a sortie. A flight (the reflex off the floor of a Slig that woke next to him, a hurried GoTo)
// goes up at once: the Slig there has seen him already, waiting is what kills. RuptureFarms' path 15, off the floor of the Slig at 1582,1173 by the hoist of 1389.
TEST(BotGoTo, AHurriedClimbUnderAHoistIsNotWaitedForTheSligsBacks)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
    in.mLines.push_back(Line(1540, 214, 1700, 214, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 315);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph probe;
    probe.Build(in);
    s32 under = -1;
    s32 top = -1;
    for (const NavEdge& e : probe.Edges())
    {
        if (e.mKind == EdgeKind::eHoistUp)
        {
            under = e.mFrom;
            top = e.mTo;
        }
    }
    ASSERT_GE(under, 0);
    BotTestAccess::Set(bot, in, true, probe.Nodes()[under].mX, probe.Nodes()[under].mY);
    SligAt slig = GuardAt(1614, 214, true, 0);
    slig.mMotion = 0;
    slig.mId = 9003;
    BotTestAccess::SetSligs(bot, {slig});
    // (the world has already noted the Slig as in the way once: the plain wait is what a calm climb meets)
    bot.NoteSligInTheWay(9003, under);
    const s32 to = top;
    GoToTask calm("up", [to](s32 n)
                  { return n == to; });
    const TaskStep waited = calm.Next(bot, "");
    ASSERT_EQ(waited.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(waited.mPrim.mBits & static_cast<u32>(Btn::eUp), 0u);
    GoToTask hurried("up", [to](s32 n)
                     { return n == to; });
    hurried.SetHurry(true);
    const TaskStep up = hurried.Next(bot, "");
    ASSERT_EQ(up.mKind, TaskStep::Kind::ePrim);
    EXPECT_NE(up.mPrim.mBits & static_cast<u32>(Btn::eUp), 0u);
}

// AO save_all: a running jump up a hoist is dropped for a mine on the cells he RUNS on (the stand to the take-off cell), not for one under the flight
// after the take-off: he is high over it by then. The Rupture Farms return's path 15 runs up the hoists of 5435, 5510, 5585 and 5685 off the row of
// mines of 5447..5698 from before them (30 edges lost to the check that took the cells to the hoist in, c121 used them); a mine ON the run still cuts it.
TEST(BotNav, NavGraph_ARunningJumpUpAHoistIsKeptForAMineUnderItsFlightNotItsRun)
{
    const auto jumps = [](s32 mineX1, s32 mineX2, bool onRun)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        in.mLines.push_back(Line(1439, 214, 1639, 214, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 295);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        NavFeature mine = Feature(FeatureKind::eHazard, mineX1, 300, mineX2, 320);
        in.mFeatures.push_back(mine);
        NavGraph g;
        g.Build(in);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            // (taken off from the mine's own cells: the run is on it)
            n += e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mTo].mY < 250 && g.Nodes()[e.mFrom].mY > 250 && g.Nodes()[e.mFrom].mX >= 1439 && g.Nodes()[e.mFrom].mX <= 1489 &&
                         (onRun == (e.mX >= mineX1 - 6 && e.mX <= mineX2 + 6))
                     ? 1
                     : 0;
        }
        return n;
    };
    // (under the flight, past the take-off cell of 1489: edges, none from the mine's cells)
    EXPECT_GT(jumps(1517, 1537, false), 0);
    EXPECT_EQ(jumps(1517, 1537, true), 0);
    // (on the run: none that take off from it)
    EXPECT_EQ(jumps(1485, 1515, true), 0);
}

// AO: a fall onto a floor with an awake Slog within reach of the landing (Bot::DangerAtLanding) is waited for, not made: the Scrabanian Temple's path 3,
// the fall 362,1152->388,1206 onto the Slog of 430,1205 killed him four times
TEST(BotGoTo, AFallOntoAFloorWithAnAwakeSlogAtTheLandingIsWaitedFor)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(100, 100, 300, 100, 0));
    in.mLines.push_back(Line(310, 220, 600, 220, 0));
    for (const bool slogAwake : {false, true})
    {
        NavGraph probe;
        probe.Build(in);
        s32 to = -1;
        s32 fromX = 0;
        for (const NavEdge& e : probe.Edges())
        {
            if (e.mKind == EdgeKind::eFall && probe.Nodes()[e.mFrom].mY == 100)
            {
                to = e.mTo;
                fromX = probe.Nodes()[e.mFrom].mX;
            }
        }
        ASSERT_GE(to, 0);
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, fromX, 100);
        const NavGraph& nav = bot.Nav();
        SlogAt slog;
        slog.mX = nav.Nodes()[to].mX + 40;
        slog.mY = 220;
        slog.mAsleep = !slogAwake;
        BotTestAccess::SetSlogs(bot, {slog});
        GoToTask task("down", [to](s32 n)
                      { return n == to; });
        s32 waits = 0;
        for (s32 i = 0; i < 20; i++)
        {
            const TaskStep step = task.Next(bot, "");
            waits += step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind == Prim::Kind::eWait && step.mPrim.mFrames == 2 ? 1 : 0;
        }
        EXPECT_EQ(waits >= 15, slogAwake) << "waits " << waits;
    }
}

// AO: the walk through a bird portal ends at any cell within two of the landing (NearPortalLanding) only with a danger at the landing, an awake or
// waking Slog on its floor within reach (Bot::DangerAtLanding). The Stock Yards' path 4: in at 340,1276 with the Slog of 279 about to wake, bitten walking
// back to the graph cell. The Scrabanian Temple's path 1: with none about, ending 76 off the portal sent him on a doves round trip that killed him.
TEST(BotGoTo, ThePortalLandingIsAnyCellNearItOnlyWithAnAwakeOrWakingSlogAtIt)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(250, 313, 700, 313, 0));
    NavGraph g;
    g.Build(in);
    const s32 to = g.NodeAt(400, 313, false);
    ASSERT_GE(to, 0);
    SlogAt waking;
    waking.mX = 300;
    waking.mY = 313;
    waking.mAsleep = true;
    waking.mWaking = true;
    SlogAt asleep;
    asleep.mX = 300;
    asleep.mY = 313;
    asleep.mAsleep = true;
    SlogAt far = waking;
    far.mX = 2000;
    SlogAt other = waking;
    other.mY = 600;
    EXPECT_TRUE(Bot::Bot::DangerAtLanding(g, {waking}, to));
    EXPECT_FALSE(Bot::Bot::DangerAtLanding(g, {}, to));
    EXPECT_FALSE(Bot::Bot::DangerAtLanding(g, {asleep}, to));
    EXPECT_FALSE(Bot::Bot::DangerAtLanding(g, {far}, to));
    EXPECT_FALSE(Bot::Bot::DangerAtLanding(g, {other}, to));
}

// AO: a running jump up a hoist whose run goes over two mines of different switches is kept, not cut (it was cut as "no one mine to wait for"): the first
// mine is the edge's condition, the other is in NavEdge::mMoreClear, which Domain makes a precondition and Bot::EdgeCostFn refuses while it is there.
// The Rupture Farms return's path 15 (7 such edges off the row of 5447..5698) and the Stock Yards' return path 3 (4561 and 4586 up the hoist of 4449).
TEST(BotNav, NavGraph_ARunOverTwoMinesOfDifferentSwitchesIsKeptWithBothSwitches)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 640;
    in.mCamH = 480;
    in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
    in.mLines.push_back(Line(1239, 214, 1639, 214, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1402, 214, 1426, 320);
    hoist.mDir = 0;
    in.mFeatures.push_back(hoist);
    const s32 mines[][3] = {{1450, 1474, 9012}, {1475, 1520, 9011}};
    for (const auto& m : mines)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, m[0], 294, m[1], 318);
        mine.mSwitch = m[2];
        in.mFeatures.push_back(mine);
    }
    NavGraph g;
    g.Build(in);
    s32 kept = 0;
    for (const NavEdge& e : g.Edges())
    {
        const NavNode& a = g.Nodes()[e.mFrom];
        if (e.mKind == EdgeKind::eRunJump && a.mY > 250 && g.Nodes()[e.mTo].mY < 250 && a.mX == 1489 && e.mRunUpClear >= 0 && !e.mMoreClear.empty())
        {
            kept++;
            std::vector<s32> both = e.mMoreClear;
            both.push_back(e.mRunUpClear);
            std::vector<s32> sw;
            for (const s32 f : both)
            {
                sw.push_back(in.mFeatures[static_cast<std::size_t>(f)].mSwitch);
            }
            std::sort(sw.begin(), sw.end());
            EXPECT_EQ(sw, (std::vector<s32>{9011, 9012}));
        }
    }
    EXPECT_GT(kept, 0);
}

// AO, saving them: a hello is planned only from hung under its cell: the hoist up that ends in the cell gives the fact the hello needs
TEST(BotAoGreet, AGreetingNeedsTheHangTheHoistUpToItsCellGives)
{
    bool built = false;
    bool fact = false;
    const std::string text = GreetOffPlan(true, false, &built, false, false, nullptr, true, &fact);
    EXPECT_TRUE(built) << text;
    EXPECT_TRUE(fact) << text;
}

// Leading: is there ANY state of the Slig from which the leg is certain not to be looked at (Slig#10005 of Rupture Farms' path 18, beat 354..503)
TEST(BotZWindow, EverFits)
{
    const ZWindow::Params p = ZWindow::ParamsFor(false);
    ZWindow::Slig beat;
    beat.mLeftEnd = 354;
    beat.mRightEnd = 503;
    beat.mPauseLeft = 30;
    beat.mPauseRight = 30;
    ZWindow::Leg wide;
    wide.mXa = 390;
    wide.mXb = 591;
    wide.mScreenLo = 0;
    wide.mScreenHi = 1023;
    // The whole beat and both sides of it, 81 frames: in no state
    EXPECT_FALSE(ZWindow::EverFits(beat, wide, p, 81));
    // The 6 frames left of the whole beat: in some
    ZWindow::Leg left;
    left.mXa = 293;
    left.mXb = 327;
    left.mScreenLo = 0;
    left.mScreenHi = 1023;
    EXPECT_TRUE(ZWindow::EverFits(beat, left, p, 6));
    // A beat that is not known: nothing is certain
    ZWindow::Slig unknown;
    EXPECT_FALSE(ZWindow::EverFits(unknown, left, p, 6));
}

// Leading: a Slig of the background that shoots into the foreground, with no leg of the lead's way that passes it, is needed gone first
TEST(BotAoSaves, ALeadUnderABackgroundShooterNeedsItGone)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(163, 316, 747, 316, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 600, 286, 624, 316);
    portal.mSwitch = 1;
    in.mFeatures.push_back(portal);
    NavGraph g;
    g.Build(in);
    World world;
    SligAt slig;
    slig.mId = 10005;
    slig.mX = 505;
    slig.mY = 235;
    slig.mHalf = true;
    slig.mZShoot = true;
    slig.mBeatMin = 354;
    slig.mBeatMax = 503;
    slig.mBeatPause = 30;
    world.mSligs.push_back(slig);
    const Entity mud = MakeEntity(EntityKind::eMudokon, 10022, 420, 280, 444, 316);
    Entity bp = MakeEntity(EntityKind::eBirdPortal, 1002, 600, 286, 624, 316);
    bp.mRescuePortal = true;
    const std::vector<Goap::Fact> needs = Domain::LeadWayShooters(g, world, mud, bp);
    ASSERT_EQ(needs.size(), 1u);
    EXPECT_EQ(needs[0].mKey, Key::Mud(10005));
    EXPECT_EQ(needs[0].mValue, 2);
    // One that does not shoot into the foreground, or one asleep: none
    world.mSligs[0].mZShoot = false;
    EXPECT_TRUE(Domain::LeadWayShooters(g, world, mud, bp).empty());
    world.mSligs[0].mZShoot = true;
    world.mSligs[0].mAsleep = true;
    EXPECT_TRUE(Domain::LeadWayShooters(g, world, mud, bp).empty());
}

// At a stop but still walking (in from a screen they do not watch): to rest on the stop's cell first, then the hold. Held walking, he slides out
// of the cover and the way out of the open is gone at once with no window (Rupture Farms' path 18, back from 1389: held at 615, slid to 590, shot at 415)
TEST(BotZCross, ComingInWalkingHeIsFirstBroughtToRestOnTheStop)
{
    ZScene scene;
    SligAt atItsEnd = ZScene::Slig(240, true);
    atItsEnd.mMotion = 0;
    atItsEnd.mZShootDelay = 1;
    const s32 stopX = scene.mNav.Nodes()[scene.mCur].mX;
    scene.mAbe.mMove = Move::eWalk;
    const ZCrossing::Answer rest = scene.Ask({atItsEnd});
    ASSERT_EQ(rest.mKind, ZCrossing::Kind::eGo);
    EXPECT_TRUE(rest.mDirect);
    EXPECT_EQ(rest.mAim, stopX);
    EXPECT_EQ(rest.mStop, scene.mCur);
    // At rest on it: the hold
    scene.Place(stopX);
    EXPECT_EQ(scene.Ask({atItsEnd}).mKind, ZCrossing::Kind::eHold);
}

// Leading, only "no first sight" passes a leg: a Slig that sees the leg at once but fires after the leg is covered again (a long z delay) lets
// him go alone (W6's second half) and holds the pair (a bullet meant for him finds the Mudokon at his x, with no cover test)
TEST(BotZCross, LeadingOnlyNoFirstSightPasses)
{
    SligAt looksNow = ZScene::Slig(300, false);
    looksNow.mZShootDelay = 90;
    ZScene alone;
    EXPECT_EQ(alone.Ask({looksNow}).mKind, ZCrossing::Kind::eGo);
    ZScene pair;
    pair.mAbe.mFrame = 0;
    std::vector<s32> way;
    pair.mNav.FindPath(pair.mCur, pair.mGoal, [](const NavEdge& e) { return e.mCost; }, way);
    ASSERT_FALSE(way.empty());
    EXPECT_EQ(pair.mCross.Ask(pair.mNav, pair.mAbe, {looksNow}, way, pair.mCur, 0, true).mKind, ZCrossing::Kind::eHold);
}

// AO: a walk over a screen's edge is not guarded by a Slig whose beat goes over it (one with a cell on the screen it starts from); one that
// stays on the far screen keeps the guard (the Stock Yards' path 2, 2663 to 3312; the Rupture Farms return's path 4)
TEST(BotAoSaves, AWalkOverAScreensEdgeIsNotGuardedByASligWhoseBeatGoesOverIt)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 213, 1639, 213, 0));
    NavGraph g;
    g.Build(in);
    const auto guarded = [&](s32 beatMin, s32 beatMax)
    {
        bool any = false;
        for (bool left : {true, false})
        {
            World world;
            SligAt slig;
            slig.mId = 7000;
            slig.mX = 462;
            slig.mY = 213;
            slig.mFacingLeft = left;
            slig.mBeatMin = beatMin;
            slig.mBeatMax = beatMax;
            world.mSligs.push_back(slig);
            for (const NavEdge& e : g.Edges())
            {
                if (e.mKind == EdgeKind::eWalk && g.Nodes()[e.mFrom].mX > 1000 && g.Nodes()[e.mTo].mX < 700 && g.CameraOf(g.Nodes()[e.mFrom].mX, 208) != g.CameraOf(g.Nodes()[e.mTo].mX, 208))
                {
                    any = any || Domain::LandsBySlig(g, world, e, nullptr, true);
                }
            }
        }
        return any;
    };
    // (a beat on the far screen only: guarded; a beat that reaches the screen the walk starts from: not)
    EXPECT_TRUE(guarded(300, 500));
    EXPECT_FALSE(guarded(300, 1500));
}

// AO: the walk first: a leg a walk fits is gone at a walk, a run only when no walk has its window (the Scrabanian Temple 1's 4636 -> 5360)
TEST(BotZCross, AWalkThatFitsIsTakenBeforeARun)
{
    // From 540 in the open to the cover of 1290..1390 (750 px, the pilot runs that): a Slig slow to look, so the walk fits the window too
    SligAt slow = ZScene::Slig(300, false);
    slow.mZShootDelay = 90;
    ZScene scene(true, 1340, 540);
    ZCrossing::Answer a = scene.Ask({slow});
    for (s32 i = 0; i < 6 && a.mKind == ZCrossing::Kind::eGo && a.mSay.rfind("ZCrossing: go", 0) != 0; i++)
    {
        a = scene.Ask({slow});
    }
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eGo);
    EXPECT_EQ(a.mGait, Gait::eWalk);
    EXPECT_GT(std::abs(scene.mNav.Nodes()[a.mStop].mX - 540), 125);
}

// AO: a run is let go only above the pilot's threshold (a leg of a hundred px is walked), and does not end at a stop whose cover the slide of
// kRunStop behind it leaves (Scrabanian Temple 1: 5385 in the cover 5338..5422, a run to it slid over the edge)
TEST(BotZCross, ARunLegEndsAtRestOnItsStop)
{
    // A cover 400..700: a stop at 450 slides 56 on to 506 (in), a stop at 660 to 716 (out of the cover: over its end); going left, 660 -> 604 is in
    NavInput in;
    in.mIsAe = false;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mZBodyScale = 100;
    in.mLines.push_back(Line(240, 200, 1000, 200, 0));
    NavFeature rock = Feature(FeatureKind::eZCover, 400, 140, 700, 202);
    rock.mAnyScale = true;
    in.mFeatures.push_back(rock);
    NavGraph nav;
    nav.Build(in);
    // Every covered cell: the run's slide is kept in the cover exactly when the box 56 on is covered, and both kinds are there
    s32 kept = 0;
    s32 lost = 0;
    for (const NavNode& n : nav.Nodes())
    {
        if (!ZCrossing::Covered(nav, n))
        {
            continue;
        }
        for (const s32 dir : {-1, 1})
        {
            const bool stays = ZCrossing::RunSlideStaysCovered(nav, n, dir);
            EXPECT_EQ(stays, ZCrossing::StandingCovered(nav, n.mX + dir * ZCrossing::kRunStop, n.mY));
            kept += stays ? 1 : 0;
            lost += stays ? 0 : 1;
        }
    }
    EXPECT_GT(kept, 0);
    EXPECT_GT(lost, 0);
    // (a stop that is no cover has no slide to keep in)
    EXPECT_TRUE(ZCrossing::RunSlideStaysCovered(nav, nav.Nodes()[0], 1) || ZCrossing::Covered(nav, nav.Nodes()[0]));
}


// AO: a flying mine that goes round over a ZCrossing leg is a step-by-step leg, not a run into it (Scrabanian 6: the run 3437 -> 3687 met the
// mine at 3543 coming the other way: dead at 3487 on every retry)
TEST(BotZCross, AMineOverTheLegIsNotRunInto)
{
    ::Bot::BombCycle::Seen mine;
    mine.mX = 3543 * 256;
    mine.mY = 1752 * 256;
    EXPECT_TRUE(::Bot::GoToTask::MineOnLeg({mine}, 3437, 3687, 1766));
    mine.mX = 4400 * 256;
    EXPECT_FALSE(::Bot::GoToTask::MineOnLeg({mine}, 3437, 3687, 1766));
    mine.mX = 3543 * 256;
    mine.mY = 1300 * 256;
    EXPECT_FALSE(::Bot::GoToTask::MineOnLeg({mine}, 3437, 3687, 1766));
    EXPECT_FALSE(::Bot::GoToTask::MineOnLeg({}, 3437, 3687, 1766));
}

// AO, saving them: an awake Slig of the landing's screen widens the end of a portal crossing only when it looks at the landing: one of the background
// that shoots into the foreground, or one on the landing's floor. Slig#7000 on 318 under the landing of 213 (Scrabanian Temple 1) does not: the crossing
// was ended 50 px short of the cell, with the bird portal 76 off, and #8003 and #8007 were lost.
TEST(BotPortalLanding, ASligOnAFloorFarUnderTheLandingDoesNotWatchIt)
{
    EXPECT_FALSE(::Bot::GoToTask::SligWatchesLanding(false, 318, 213, false));
    EXPECT_TRUE(::Bot::GoToTask::SligWatchesLanding(false, 225, 213, false));
    EXPECT_TRUE(::Bot::GoToTask::SligWatchesLanding(true, 318, 213, false));
    EXPECT_FALSE(::Bot::GoToTask::SligWatchesLanding(false, 235, 213, true));
}

// AO, saving them: no waiting under a hoist for the back of a Slig of his own floor whose beat goes over the hoist's foot (Scrabanian Temple 1:
// Slig#7000 over 1353..1577, the hoist at 1539: waited under, he was shot on six tries and #8003, #8007 were lost)
TEST(BotHoistWait, ASligWhoseBeatGoesOverTheFootIsNoOneToWaitFor)
{
    EXPECT_TRUE(::Bot::GoToTask::BeatCrossesFoot(1353, 1577, 1539));
    EXPECT_FALSE(::Bot::GoToTask::BeatCrossesFoot(1389, 1550, 1539));
    EXPECT_FALSE(::Bot::GoToTask::BeatCrossesFoot(1560, 1640, 1539));
    EXPECT_FALSE(::Bot::GoToTask::BeatCrossesFoot(1539, 1539, 1539));
}

// AO, saving them: a grenade comes back off a claw as it does off an orb (SecurityClaw sets CanExplode: Grenade::OnCollision_BounceOff),
// off the box of all it covers as it swings, so a shot at it is one by where the flight has it after that. The Rupture Farms return's
// path 16, SecurityOrb#10010 at 3537,1137: "from 3462,1173 ... to go off at 3570,1154" came back off the claw's corner at 3548,1105,
// fell down the gap to the floor under, and went off by the Mudokon there and him (4 of 4).
TEST(BotGrenadeTargets, AnAoClawIsOneAGrenadeComesBackOffLikeAnOrb)
{
    NavInput in;
    in.mIsAe = false;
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


// AO, saving them: a Mudokon that dies with him at other things again and again is lost, but not one that dies of what he throws himself: a rock or
// grenade of his in the air at the death (the thing flying is gone as it goes off). The Rupture Farms return's path 16: #10012 killed by his own grenades
// that came back off a claw, 4 times, and given up as one that dies whatever he does.
TEST(BotMudFate, ADeathOfHisOwnThrowIsNoDeathElsewhereAndNoFate)
{
    // (in the air at the frame, or within a few before it)
    EXPECT_TRUE(::Bot::Bot::OwnThrowAtDeath(36383, 36379));
    EXPECT_TRUE(::Bot::Bot::OwnThrowAtDeath(36383, 36383));
    EXPECT_FALSE(::Bot::Bot::OwnThrowAtDeath(36383, 36300));
    // (not one seen later, as after a rewind, and not none seen)
    EXPECT_FALSE(::Bot::Bot::OwnThrowAtDeath(36383, 36400));
    EXPECT_FALSE(::Bot::Bot::OwnThrowAtDeath(36383, 0));
    // (the count: his own throw, his own Slig's shot and the rescue itself are not deaths elsewhere)
    EXPECT_EQ(::Bot::Bot::AoMudDeathCount(false, false, false), 1);
    EXPECT_EQ(::Bot::Bot::AoMudDeathCount(false, false, true), 0);
    EXPECT_EQ(::Bot::Bot::AoMudDeathCount(false, true, false), 0);
    EXPECT_EQ(::Bot::Bot::AoMudDeathCount(true, false, false), 0);
}

// AO save_all: every Mudokon saved is named in the log, the led one and those who go into the open portal by themselves
TEST(BotLog, ARescueNamesEveryMudokonThatWentThrough)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    World& world = BotTestAccess::TheWorld(bot);
    for (const u32 id : {10000u, 10005u, 10006u, 4005u})
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, id, 300, 60, 324, 100));
    }
    // three of the four gone, the count up by three, nobody killed
    const std::string log = BotTestAccess::NameRescued(bot, {10000, 10005, 10006, 4005}, {10000, 10005, 10006}, 3, 0);
    EXPECT_NE(log.find("rescued: Mudokon#10000"), std::string::npos) << log;
    EXPECT_NE(log.find("rescued: Mudokon#10005"), std::string::npos) << log;
    EXPECT_NE(log.find("rescued: Mudokon#10006"), std::string::npos) << log;
    EXPECT_EQ(log.find("rescued: Mudokon#4005"), std::string::npos) << log;
}


// ---- Scrabanian Temple's path 6: the moving bomb over the floor 3412..3687 (research/ao_scrabania6_plan.md, measured by hand) ----

// The mine: a closed track of 8 lines at 3.0 a frame, 122 frames a lap; its box is the widest of its animation (x -16..+14, y -30..-2 of
// where it is, the bottom of its box over the track)
static NavInput Scrabania6Track()
{
    NavInput in;
    const s32 xs[] = {3474, 3474, 3481, 3619, 3628, 3628, 3618, 3480, 3474};
    const s32 ys[] = {1746, 1721, 1715, 1715, 1721, 1747, 1752, 1752, 1746};
    for (s32 i = 0; i < 8; i++)
    {
        in.mLines.push_back(Line(xs[i], ys[i], xs[i + 1], ys[i + 1], 8));
    }
    in.mFeatures.push_back(Feature(FeatureKind::eFlyingMine, 3462, 1716, 3486, 1746));
    return in;
}

static TestMine Scrabania6Mine()
{
    TestMine mine;
    mine.mXs = {3474, 3474, 3481, 3619, 3628, 3628, 3618, 3480, 3474};
    mine.mYs = {1746, 1721, 1715, 1715, 1721, 1747, 1752, 1752, 1746};
    mine.mPace = 3.0;
    mine.mSpeed = 3.0;
    return mine;
}

static BombCycle::Seen Scrabania6Seen(const TestMine& mine)
{
    BombCycle::Seen seen = mine.Seen(7);
    seen.mLeft = -16;
    seen.mRight = 14;
    seen.mTop = -30;
    seen.mBottom = -2;
    return seen;
}

// A cycle that has watched the mine for some laps, ending the frame its lap begins (at the bottom of its left side, x 3474)
static BombCycle Scrabania6Cycle()
{
    BombCycle cycle;
    cycle.SetTracks(5, BombCycle::Tracks(Scrabania6Track()));
    TestMine mine = Scrabania6Mine();
    double last = 0.0;
    for (u32 f = 1; f < 2000; f++)
    {
        cycle.Observe(f, 5, {Scrabania6Seen(mine)});
        last = mine.mAlong;
        mine.Step();
        if (f > 400 && mine.mAlong < last)
        {
            cycle.Observe(f + 1, 5, {Scrabania6Seen(mine)});
            break;
        }
    }
    return cycle;
}

// AE save_all: every Mudokon saved is named in the log, the led one and those who go into the open portal by themselves
TEST(BotLog, ARescueNamesEveryMudokonThatWentThroughInAE)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    World& world = BotTestAccess::TheWorld(bot);
    for (const u32 id : {10000u, 10005u, 10006u, 4005u})
    {
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, id, 300, 60, 324, 100));
    }
    // three of the four gone, the count up by three, nobody killed
    const std::string log = BotTestAccess::NameRescued(bot, {10000, 10005, 10006, 4005}, {10000, 10005, 10006}, 3, 0);
    EXPECT_NE(log.find("rescued: Mudokon#10000"), std::string::npos) << log;
    EXPECT_NE(log.find("rescued: Mudokon#10005"), std::string::npos) << log;
    EXPECT_NE(log.find("rescued: Mudokon#10006"), std::string::npos) << log;
    EXPECT_EQ(log.find("rescued: Mudokon#4005"), std::string::npos) << log;
}


// The ten goes measured by hand (research/ao_scrabania6_plan.md, end): a run from 3412 to the well, the first step d frames after the mine is at
// the bottom of its left side: alive at d = 5, 7, 12, 17, 22 (and 12 again), dead at 26 (3643) and at 3 (3455). The model's box is the widest of the
// mine's animation, so its good frames are two fewer at each end of the measured ones, around the same middle (7..20 against 5..22)
TEST(BotMines, Scrabania6ARunFromTheCoverGoesAtTheFramesTheHandGoesMeasured)
{
    BombCycle cycle = Scrabania6Cycle();
    ASSERT_TRUE(cycle.Known(7));
    std::vector<s32> good;
    for (s32 d = -61; d <= 61; d++)
    {
        // (the go is kFirstStep before the first step)
        if (ZCrossing::RunClearOfMines(cycle, false, 3412, 1767, 4336, d - ZCrossing::kFirstStep))
        {
            good.push_back(d);
        }
    }
    ASSERT_FALSE(good.empty());
    EXPECT_GE(good.front(), 5);
    EXPECT_LE(good.back(), 22);
    for (const s32 d : {7, 12, 17, 20})
    {
        EXPECT_NE(std::find(good.begin(), good.end(), d), good.end()) << d;
    }
    for (const s32 d : {3, 26, -3, 40})
    {
        EXPECT_EQ(std::find(good.begin(), good.end(), d), good.end()) << d;
    }
    // (one block of frames, once a lap)
    EXPECT_EQ(static_cast<s32>(good.size()), good.back() - good.front() + 1);
}

TEST(BotMines, Scrabania6TheStopsAreWhereTheMineNeverTouchesAStandOrItsSlowingDown)
{
    BombCycle cycle = Scrabania6Cycle();
    // (a standing box: 22 behind, 23 ahead: the mine's left side at 3458..3488 touches 3437, its right side to 3642 touches 3662)
    EXPECT_TRUE(ZCrossing::MineTouchesStand(cycle, false, 3437, 1767));
    EXPECT_TRUE(ZCrossing::MineTouchesStand(cycle, false, 3662, 1767));
    EXPECT_FALSE(ZCrossing::MineTouchesStand(cycle, false, 3412, 1767));
    EXPECT_FALSE(ZCrossing::MineTouchesStand(cycle, false, 3687, 1767));
    // (a run that slows into 3687 does it over 3631..3687, in the mine's reach: the stop is 3737 or beyond)
    EXPECT_TRUE(ZCrossing::MineTouchesStop(cycle, false, 3687, 1767, 1));
    EXPECT_TRUE(ZCrossing::MineTouchesStop(cycle, false, 3712, 1767, 1));
    EXPECT_FALSE(ZCrossing::MineTouchesStop(cycle, false, 3737, 1767, 1));
    EXPECT_FALSE(ZCrossing::MineTouchesStop(cycle, false, 4336, 1767, 1));
    EXPECT_TRUE(ZCrossing::MineOnWay(cycle, false, 3412, 4336, 1767));
    EXPECT_FALSE(ZCrossing::MineOnWay(cycle, false, 3700, 4336, 1767));
    // (to 3687 a run goes only in the frames 7..12 after the mine is at the bottom of its left side, by hand: 7 and 12 alive, 17 and 22 dead in the slowing down)
    const auto goes = [&cycle](s32 d)
    {
        return ZCrossing::RunClearOfMines(cycle, false, 3412, 1767, 3687, d - ZCrossing::kFirstStep);
    };
    EXPECT_TRUE(goes(7));
    EXPECT_TRUE(goes(12));
    EXPECT_FALSE(goes(17));
    EXPECT_FALSE(goes(22));
    EXPECT_FALSE(goes(3));
}

// AO, paramonia_temple path 5: the web Paramites made runners onto the rocks of foot switch 9 (PlateAmbushTask, research/ao_pt5_plan.md's
// second plan, measured by hand in 16 starts). The cells come from the switch, its droppers and the screen's edge: the last cell of the
// webs' screen on the way out (4361: the cell on the webs' side of the one whose walk goes over the edge), the cell before the nearest
// rock's near edge for the run into the barrier's tunnel (3537), and the tunnel (3437).
static PlateAmbushRules::Cells PlateCells(NavGraph& g, std::vector<Entity>& rocks)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(3312, 1293, 4711, 1293, 0));
    g.Build(in);
    rocks.push_back(MakeEntity(EntityKind::eDropper, 6000, 3550, 1090, 3574, 1114));
    rocks.push_back(MakeEntity(EntityKind::eDropper, 6001, 3603, 1090, 3627, 1114));
    const s32 back = NodeNear(g, 3612, 1293);
    const s32 past = NodeNear(g, 4561, 1293);
    const s32 on = NodeNear(g, 3412, 1293);
    EXPECT_GE(back, 0);
    EXPECT_GE(past, 0);
    EXPECT_GE(on, 0);
    return PlateAmbushRules::CellsOf(g, rocks, back, past, on, 1);
}

TEST(BotAoPlateAmbush, TheRunsCellsComeFromTheSwitchTheRocksAndTheScreensEdge)
{
    NavGraph g;
    std::vector<Entity> rocks;
    const PlateAmbushRules::Cells c = PlateCells(g, rocks);
    EXPECT_EQ(4361, c.mEdgeX);
    EXPECT_EQ(3537, c.mRunX);
    EXPECT_EQ(3437, c.mTunnelX);
    EXPECT_EQ(3562, c.mRockX);
    // (a rock gone is not the nearest)
    rocks[0].mGone = true;
    const s32 back = NodeNear(g, 3612, 1293);
    const s32 past = NodeNear(g, 4561, 1293);
    const s32 on = NodeNear(g, 3412, 1293);
    const PlateAmbushRules::Cells d = PlateAmbushRules::CellsOf(g, rocks, back, past, on, 1);
    EXPECT_EQ(3615, d.mRockX);
    EXPECT_EQ(3587, d.mRunX);
}

// The roll over the switch is begun when the nearest runner is within 7 px a frame of the 16 frames of the rock's fall and the 4 of his
// roll onto the switch, and 50 past the rock's middle: measured, rock 1 takes both at 3655..3703 as he crosses the switch, two frames
// later is too late. A Paramite that hisses, or patrols, or on another floor, is no runner.
TEST(BotAoPlateAmbush, TheRollOntoTheSwitchIsBegunWhenTheNearestRunnerWillBeUnderTheRock)
{
    NavGraph g;
    std::vector<Entity> rocks;
    const PlateAmbushRules::Cells c = PlateCells(g, rocks);
    ParamiteAt runner;
    runner.mId = 1;
    runner.mX = 3781;
    runner.mY = 1293;
    runner.mMotion = 3;
    runner.mBrain = 2;
    runner.mSub = 7;
    runner.mFacesLeft = true;
    std::vector<ParamiteAt> pack{runner};
    EXPECT_TRUE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
    pack[0].mX = 3790;
    EXPECT_FALSE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
    // (hissing, not yet running)
    pack[0].mX = 3700;
    pack[0].mSub = 3;
    EXPECT_FALSE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
    // (a patrol, not after him)
    pack[0].mSub = 7;
    pack[0].mBrain = 0;
    EXPECT_FALSE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
    // (on another floor)
    pack[0].mBrain = 2;
    pack[0].mY = 1178;
    EXPECT_FALSE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
}

// The third hisses and runs 40 frames after its hiss began: he steps back onto the switch as its hiss's last motion (17) begins
TEST(BotAoPlateAmbush, HeStepsOntoTheSwitchAsTheThirdsHissEnds)
{
    ParamiteAt third;
    third.mId = 3;
    third.mX = 3687;
    third.mY = 1293;
    third.mBrain = 2;
    third.mSub = 3;
    third.mMotion = 16;
    std::vector<ParamiteAt> pack{third};
    EXPECT_FALSE(PlateAmbushRules::Cue(pack, 1293));
    pack[0].mMotion = 17;
    EXPECT_TRUE(PlateAmbushRules::Cue(pack, 1293));
    pack[0].mBrain = 0;
    EXPECT_FALSE(PlateAmbushRules::Cue(pack, 1293));
}

// AO: the way down off a floor is timed against the mines only once each has been watched round its lap; before that the general code watches them
// (Scrabania's path 7 in the any profile: timed on a guess, shot on the way up again, the same try 39 times)
TEST(BotGoTo, TheWayDownIsTimedOnlyAgainstMinesWhoseLapIsKnown)
{
    TestMine mine;
    mine.mXs = {3440, 3500, 3500, 3440, 3440};
    mine.mYs = {760, 760, 768, 768, 760};
    mine.mPace = 3.5;
    u32 frame = 0;
    const BombCycle watched = Watched(mine, frame);
    EXPECT_TRUE(GoToTask::DescentTimable(watched));
    TestMine fresh;
    fresh.mXs = {3440, 3500, 3500, 3440, 3440};
    fresh.mYs = {760, 760, 768, 768, 760};
    fresh.mPace = 3.5;
    BombCycle cycle;
    BombCycle::Track track;
    track.mXs = fresh.mXs;
    track.mYs = fresh.mYs;
    cycle.SetTracks(5, {track});
    fresh.Step();
    cycle.Observe(1, 5, {fresh.Seen(7)});
    EXPECT_FALSE(GoToTask::DescentTimable(cycle));
}

TEST(BotAoSligs, EveryActionThatKillsAChaseSpawnersSligGivesItsScreensFloors)
{
    World world;
    Entity spawner = MakeEntity(EntityKind::eSlig, 3005, 3264, 190, 3288, 213);
    spawner.mSwitch = 172;
    spawner.mInputs[0] = 1;
    world.mEntities.push_back(spawner);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 4000, 3000, 190, 3024, 213));
    const Goap::Fact spawn{Key::Switch(World::ChaseSpawnSwitch(3005)), 1};
    const Goap::Fact zone{Key::Switch(World::ChaseZoneSwitch(3005)), 1};
    const auto actions = [] {
        return std::vector<Goap::Action>{Act("Take over Slig#3005 and burst it from 3462,214", {}, {{Key::Mud(3005), 2}}, 600), Act("Take over Slig#4000 and burst it", {}, {{Key::Mud(4000), 2}}, 600),
                                         Act("Walk", {}, {{7, 1}}, 1)};
    };
    std::vector<Goap::Action> ao = actions();
    Domain::GiveChaseKillsTheirFloors(world, false, ao);
    EXPECT_NE(std::find(ao[0].mEffects.begin(), ao[0].mEffects.end(), spawn), ao[0].mEffects.end());
    EXPECT_NE(std::find(ao[0].mEffects.begin(), ao[0].mEffects.end(), zone), ao[0].mEffects.end());
    EXPECT_EQ(ao[1].mEffects.size(), 1u);
    EXPECT_EQ(ao[2].mEffects.size(), 1u);
    std::vector<Goap::Action> ae = actions();
    Domain::GiveChaseKillsTheirFloors(world, true, ae);
    EXPECT_EQ(ae[0].mEffects.size(), 1u);
}

TEST(BotAoSaves, AGrenadeErrandIsNotAWayAnotherSaveIsLeftToBeHadBy)
{
    // Going west shuts the door behind him (switch 3); the other save's rocks are on this side, in the sack; the only way back
    // after it is the door, or a grenade errand out by an exit that comes back in on this side
    const u32 kOther = 100;
    const u32 kRocks = 60;
    std::vector<Goap::Action> actions = {
        Act("go west, the door shut behind", {{Key::kRegion, 0}}, {{Key::kRegion, 1}, {Key::Switch(3), 1}}, 10),
        Act("get rocks", {{Key::kRegion, 0}}, {{kRocks, 1}}, 5),
        Act("rescue the other", {{Key::kRegion, 0}, {kRocks, 1}}, {{kOther, 1}}, 5),
        Act("back by the door", {{Key::kRegion, 1}, {Key::Switch(3), 0}}, {{Key::kRegion, 0}}, 5),
        Act("Fetch grenades from path 18", {{Key::kRegion, 1}}, {{kRocks, 1}, {Key::kRegion, 0}}, 2500),
    };
    actions[0].mTag = 0;
    actions[4].mTag = 1;
    std::vector<DomainStep> steps(2);
    steps[1].mKind = StepKind::eGrenadeFetch;
    Goap::State start;
    start.Set(Key::kRegion, 0);
    Goap::Plan plan;
    plan.mFound = true;
    plan.mSteps = {0};
    const std::vector<std::vector<Goap::Fact>> others{{{kOther, 1}}};
    EXPECT_FALSE(Domain::StrandsSaves(start, plan, actions, others));
    EXPECT_TRUE(Domain::StrandsSavesWithoutErrands(start, plan, actions, steps, others));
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

TEST(BotAoSaves, AGoalLostToNoWayBackIsNotTakenForASligAnotherGoalNeeds)
{
    const u32 slig = Key::Mud(3005);
    const Goap::Fact a{Key::Switch(20), 1};
    const Goap::Fact b{Key::Mud(1003), 1};
    const std::vector<Goap::Action> actions = {
        // A: down into a room with no way back, the Slig burst on the way
        Act("down and burst", {{Key::kRegion, 1}, {slig, 0}}, {{slig, 2}, {Key::kRegion, 2}, a}, 10),
        // B: only from the region it is in at the start, the Slig no matter
        Act("rescue", {{Key::kRegion, 1}}, {b}, 20),
    };
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const Goap::Plan plan = Goap::Planner::Find(start, {a}, actions);
    ASSERT_TRUE(plan.mFound);
    std::string why;
    const Goap::Plan kept = BotTestAccess::PlanSparingWhy(start, {a}, actions, plan, {{a}, {b}}, {slig}, why);
    ASSERT_TRUE(kept.mFound) << why;
    EXPECT_EQ(kept.mSteps, plan.mSteps);
    EXPECT_NE(why.find("ordered, not refused"), std::string::npos) << why;
    // (B wanting the Slig as it is: the plan is looked for again without the kill, and with none there is no plan)
    const std::vector<Goap::Action> needs = {
        Act("down and burst", {{Key::kRegion, 1}, {slig, 0}}, {{slig, 2}, a}, 10),
        Act("rescue", {{slig, 0}}, {b}, 20),
    };
    const Goap::Plan burst = Goap::Planner::Find(start, {a}, needs);
    ASSERT_TRUE(burst.mFound);
    std::string refused;
    EXPECT_FALSE(BotTestAccess::PlanSparingWhy(start, {a}, needs, burst, {{a}, {b}}, {slig}, refused).mFound);
    EXPECT_NE(refused.find("not without killing a Slig"), std::string::npos) << refused;
}

TEST(BotProfile, BeenTakesAPathOfALevel)
{
    Profile profile;
    std::string error;
    ASSERT_TRUE(Profile::Parse("save_all,seed=1,been=rupture_farms,been=rupture_farms_return/19,been=rupture_farms_return/18,been=stock_yards/3,been=rupture_farms_return/x", profile, error)) << error;
    EXPECT_EQ(BotTestAccess::BeenPaths(profile, "rupture_farms_return"), (std::set<s32>{18, 19}));
    EXPECT_EQ(BotTestAccess::BeenPaths(profile, "stock_yards"), (std::set<s32>{3}));
    EXPECT_TRUE(BotTestAccess::BeenPaths(profile, "board_room").empty());
    // (path 16 with Mudokons in 15, 16, 18, 19: the fresh bot is to stock up nowhere, the one told it has been in 18 and 19 only in 15)
    const std::set<s32> with{15, 16, 18, 19};
    EXPECT_EQ(BotTestAccess::GrenadeNoStock(with, {16}, 16, -1), (std::set<s32>{15, 18, 19}));
    EXPECT_EQ(BotTestAccess::GrenadeNoStock(with, {16, 18, 19}, 16, -1), (std::set<s32>{15}));
}

TEST(BotProfile, AnErrandBackToAPathIsAskedFor)
{
    ::Bot::Bot bot;
    EXPECT_FALSE(bot.OnErrandBackTo(5, 16));
    BotTestAccess::SetErrands(bot, 5, 16, -1, -1);
    EXPECT_TRUE(bot.OnErrandBackTo(5, 16));
    EXPECT_FALSE(bot.OnErrandBackTo(5, 15));
    EXPECT_FALSE(bot.OnErrandBackTo(6, 16));
    BotTestAccess::SetErrands(bot, -1, -1, 5, 16);
    EXPECT_TRUE(bot.OnErrandBackTo(5, 16));
}

TEST(BotTasks, AWellThatLeftHimOnTheFloorHeWentInFromIsNotLearnt)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(0, 395, 1000, 395, 0));
    in.mLines.push_back(Line(0, 100, 600, 100, 0));
    NavGraph g;
    g.Build(in);
    const s32 onFloor = g.NodeAt(300, 395, false);
    const s32 onLedge = g.NodeAt(300, 100, false);
    ASSERT_GE(onFloor, 0) << g.Text();
    ASSERT_GE(onLedge, 0) << g.Text();
    NavEdge well;
    well.mKind = EdgeKind::eWell;
    well.mFrom = onFloor;
    well.mTo = onLedge;
    EXPECT_FALSE(GoToTask::LearnsWhereLed(g, well, g.NodeAt(450, 395, false)));
    EXPECT_TRUE(GoToTask::LearnsWhereLed(g, well, onLedge));
}

// AO: the Scrabanian Temple's path 9, the right ledge 1552..1723,1177 over the floor 1142..1724,1277 of Scrab#2008 (bounds 1147..1589): the real geometry, the hoist at 1551..1575 from the floor
static void TempleRightLedgeOverTheScrabsFloor(NavInput& in, ::Bot::Bot& bot, s32 scrabX, bool facesLeft, s32 motion, s32 abeX)
{
    in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(1552, 1177, 1723, 1177, 0));
    in.mLines.push_back(Line(1142, 1277, 1724, 1277, 0));
    in.mLines.push_back(Line(1627, 1048, 1627, 1352, 2));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 1551, 1181, 1575, 1286));
    in.mFeatures.back().mDir = 0;
    BotTestAccess::Set(bot, in, true, abeX, 1176);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eScrab, 2008, 1379, 1256, 1403, 1280));
    ScrabAt scrab;
    scrab.mId = 2008;
    scrab.mX = scrabX;
    scrab.mY = 1277;
    scrab.mMotion = motion;
    scrab.mFacesLeft = facesLeft;
    world.mScrabBoundsLeft.push_back({1147, 1277});
    world.mScrabBoundsRight.push_back({1589, 1277});
    world.mScrabs.push_back(scrab);
}

// AO: a stint that does not go by the hop is planned from where he stands, not from the take-off cell of a hop he has no run-up for: the edges kept for the way began at
// the take-off cell and lacked the walk from his own cell, "no route ... (refused: walk ...)". The Scrabanian Temple's path 7, from 4636,694, the Exit to path 10, in the full games.
TEST(BotScrabWary, AStintThatDoesNotGoByTheHopIsPlannedFromWhereHeStandsNotFromTheHopsRunUp)
{
    NavInput in;
    ::Bot::Bot bot;
    TempleRightLedgeOverTheScrabsFloor(in, bot, 1170, true, 102, 1614);
    // (the let down by the hoist is the way: the goal is the floor under it, not what a hop lands on)
    const s32 goal = NodeNear(bot.Nav(), 1564, 1277);
    ScrabWaryTask task("by the hoist", goal, 0, 0);
    bool failed = false;
    bool moved = false;
    for (s32 i = 0; i < 1500 && !failed && !moved; i++)
    {
        BotTestAccess::Put(bot, 1614, 1176);
        const TaskStep step = task.Next(bot, "");
        failed = step.mKind == TaskStep::Kind::eFailed;
        moved = step.mKind == TaskStep::Kind::ePrim && step.mPrim.mKind != Prim::Kind::eWait;
    }
    EXPECT_FALSE(failed);
    EXPECT_TRUE(moved);
}

TEST(BotScrabWary, TheRunUpIsOnlyTakenWhereTheWayGoesOnAlongTheFloorPastTheLandingForAsLongAsARunTakesToStop)
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(1552, 1177, 1723, 1177, 0));
    in.mLines.push_back(Line(1142, 1277, 1724, 1277, 0));
    in.mLines.push_back(Line(1627, 1048, 1627, 1352, 2));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 1551, 1181, 1575, 1286));
    in.mFeatures.back().mDir = 0;
    // (the well on the floor at 1364 that puts him at 1314, on the same floor)
    NavFeature well = Feature(FeatureKind::eWellLocal, 1352, 1256, 1376, 1280);
    well.mC = 1314;
    well.mD = 1277;
    in.mFeatures.push_back(well);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 1614, 1176);
    const NavGraph& nav = bot.Nav();
    const s32 take = NodeNear(nav, 1564, 1177);
    const s32 land = NodeNear(nav, 1439, 1277);
    std::vector<s32> way;
    ASSERT_TRUE(nav.FindPath(take, NodeNear(nav, 1189, 1277), [&](const NavEdge& e) -> s32 { return e.mKind == EdgeKind::eWell ? 1 : e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eWalk ? 5 : -1; }, way));
    ASSERT_GE(way.size(), static_cast<std::size_t>(3));
    ASSERT_EQ(nav.Edges()[static_cast<std::size_t>(way[0])].mKind, EdgeKind::eHop);
    bool overTheWell = false;
    for (std::size_t i = 1; i < way.size(); i++)
    {
        overTheWell = overTheWell || nav.Edges()[static_cast<std::size_t>(way[i])].mKind == EdgeKind::eWell;
    }
    ASSERT_TRUE(overTheWell);
    EXPECT_GE(BotTestAccess::RunOnAfterOf(nav, way, land, true), BotTestAccess::RunOnCells());
    // (the same way with a ride after the landing in place of the rest)
    std::vector<s32> hopThenHoist{way[0]};
    for (std::size_t k = 0; k < nav.Edges().size() && hopThenHoist.size() < 2; k++)
    {
        if (nav.Edges()[k].mKind == EdgeKind::eHoistUp)
        {
            hopThenHoist.push_back(static_cast<s32>(k));
        }
    }
    ASSERT_EQ(hopThenHoist.size(), static_cast<std::size_t>(2));
    EXPECT_LT(BotTestAccess::RunOnAfterOf(nav, hopThenHoist, land, true), BotTestAccess::RunOnCells());
}

TEST(BotDisarm, AUxbStandIsDearerByDistanceOnlyInAbesOwnRegion)
{
    NavInput in = UxbBeatFloor();
    in.mIsAe = true;
    in.mLines.push_back(Line(2200, 319, 2500, 319, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity uxb = MakeEntity(EntityKind::eUxb, 7005, 1328, 300, 1352, 319);
    uxb.mSwitch = 8005;
    world.mEntities.push_back(uxb);
    const s32 near = g.NodeAt(1264, 319, false);
    const s32 away = g.NodeAt(2200, 319, false);
    ASSERT_GE(near, 0) << g.Text();
    ASSERT_GE(away, 0) << g.Text();
    const auto costs = [&](s32 abe)
    {
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        std::set<s32> c;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Turn off UXB") == 0)
            {
                c.insert(a.mCost);
            }
        }
        return c;
    };
    EXPECT_EQ(costs(near).size(), 2u);
    EXPECT_EQ(costs(away).size(), 1u);
}

TEST(BotCheckpoints, TheFirstSaveAfterARescueIsAFloorTheTriesOfALaterErrandDoNotPopPast)
{
    // (the save after #8011 and #8013 in Stock Yards' path 2, rescued 33 -> 35)
    EXPECT_TRUE(::Bot::Bot::RescueFloor(true, 33, 35));
    EXPECT_FALSE(::Bot::Bot::RescueFloor(true, 35, 35));
    // (a run that does not save them keeps none)
    EXPECT_FALSE(::Bot::Bot::RescueFloor(false, 33, 35));
    // The newest save used up goes back to the one before it, the same path, unless it is a floor
    EXPECT_TRUE(::Bot::Bot::PopsForTries(false, 6, 6, true));
    EXPECT_FALSE(::Bot::Bot::PopsForTries(true, 6, 6, true));
    EXPECT_FALSE(::Bot::Bot::PopsForTries(false, 5, 6, true));
    EXPECT_FALSE(::Bot::Bot::PopsForTries(false, 6, 6, false));
}

TEST(BotCheckpoints, ASaveAfterARescueIsNotPoppedPastAndItsErrandIsRuledOutFromIt)
{
    // The saves of Stock Yards' path 2: the entry (33 rescued), the floor after #8011 and #8013 (35), and two later ones that have been tried out
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    BotTestAccess::Set(bot, in, true, 100, 100);
    const s32 key = 0;
    BotTestAccess::AddSave(bot, key, 33, false, 0, 87771);
    BotTestAccess::AddSave(bot, key, 35, true, 2, 91500);
    BotTestAccess::AddSave(bot, key, 35, false, 6, 92355);
    BotTestAccess::SetTask(bot, ClearSligTask::Ambush(), "Cross portal 3537,800->5410,315");
    // The newest is used up: the one before it is the floor, and that has its tries left: nothing ruled out, the floor is where he goes back to
    EXPECT_FALSE(BotTestAccess::BackFromTriesUsed(bot));
    EXPECT_EQ(BotTestAccess::SaveFrames(bot), (std::vector<u32>{87771, 91500}));
    // The floor's tries used up as well: its errand is ruled out, its tries are new, and it is not popped past
    BotTestAccess::SetAttempts(bot, 1, 6);
    EXPECT_TRUE(BotTestAccess::BackFromTriesUsed(bot));
    EXPECT_EQ(BotTestAccess::SaveFrames(bot), (std::vector<u32>{87771, 91500}));
    EXPECT_EQ(BotTestAccess::AttemptsOfNewest(bot), 0);
    EXPECT_TRUE(BotTestAccess::RuledOut(bot, key, "Cross portal 3537,800->5410,315"));
    // The same errand ruled out already: nothing to rule out, the old way (stuck, back past the newest save) is the caller's
    BotTestAccess::SetAttempts(bot, 1, 6);
    EXPECT_FALSE(BotTestAccess::BackFromTriesUsed(bot));
    EXPECT_EQ(BotTestAccess::SaveFrames(bot), (std::vector<u32>{87771, 91500}));
}

TEST(BotCheckpoints, AFloorRuleThatLeftNoWayOutIsTakenBackAndTheSavesAreOnlyAsFarBackAsTheOneBeforeTheFloor)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    BotTestAccess::Set(bot, in, true, 100, 100);
    const s32 key = 0;
    // The saves: the entry, one on the way, the floor after a rescue, and one after it
    BotTestAccess::AddSave(bot, key, 33, false, 0, 87771);
    BotTestAccess::AddSave(bot, key, 33, false, 2, 90100);
    BotTestAccess::AddSave(bot, key, 35, true, 6, 91500);
    BotTestAccess::SetTask(bot, ClearSligTask::Ambush(), "Cross portal 1389,1276->3562,234");
    // Another way out left (the plan is made again from the floor, nothing is stuck): the rule stands, the floor is where he goes back to
    ASSERT_TRUE(BotTestAccess::BackFromTriesUsed(bot));
    EXPECT_TRUE(BotTestAccess::RuledOut(bot, key, "Cross portal 1389,1276->3562,234"));
    EXPECT_EQ(BotTestAccess::SaveFrames(bot), (std::vector<u32>{87771, 90100, 91500}));
    // (a stuck of another kind is not its business)
    EXPECT_FALSE(BotTestAccess::UndoFloorRule(bot, StuckWhy::eOther));
    EXPECT_TRUE(BotTestAccess::RuledOut(bot, key, "Cross portal 1389,1276->3562,234"));
    // The crossing is the only way out (stuck, no plan): the rule is taken back and he goes back as far as the save before the floor, not to the entry
    EXPECT_TRUE(BotTestAccess::UndoFloorRule(bot, StuckWhy::eNoPlan));
    EXPECT_FALSE(BotTestAccess::RuledOut(bot, key, "Cross portal 1389,1276->3562,234"));
    EXPECT_EQ(BotTestAccess::SaveFrames(bot), (std::vector<u32>{87771, 90100}));
    // (and once only for what was ruled out)
    EXPECT_FALSE(BotTestAccess::UndoFloorRule(bot, StuckWhy::eNoPlan));
}

// The Barracks' path 14 (comb7: 19 of 48 full, ae2j 36): aeb9's block for a flying Slig on its round took the loose flier A for its own errand while the
// flown one was sent to burst an orb, found no place to hold and left it standing 1500 frames at A's lap corner. It is not for an orb errand.
TEST(BotFlier, TheRoundBlockIsNotForAnErrandToBurstAnOrb)
{
    EXPECT_TRUE(FlierBombTask::RoundBlockApplies(false));
    EXPECT_FALSE(FlierBombTask::RoundBlockApplies(true));
}

// The Barracks' path 14, s4 r80: after three hides at one cell that ended with the flying Slig never gone by, the walk to a shadow was begun again from the shadow
// itself, ended in the same frame and began again until the process crashed. A spent hide begins neither.
TEST(BotFlier, ASpentHideBeginsNoWalkToAShadowEither)
{
    EXPECT_FALSE(::Bot::Bot::HideIsSpent(true, 2));
    EXPECT_TRUE(::Bot::Bot::HideIsSpent(true, 3));
    EXPECT_FALSE(::Bot::Bot::HideIsSpent(false, 3));
}

// Bonewerkz' path 2, Annex 6 (any: stuck, 6 of 6): the Slogs are behind slam door #14000 until the foot switch. That a Slog cannot get to him with a slam door
// shut between is a fact of the game, no matter what is being done.
TEST(BotSlog, BehindAShutSlamDoorCannotGetToHim)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = false;
    NavFeature door = Feature(FeatureKind::eBarrier, 150, 60, 170, 100);
    door.mSolid = true;
    door.mSwitch = 5;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mSwitches[5] = 0;
    SlogAt slog;
    slog.mX = 250;
    slog.mY = 100;
    EXPECT_FALSE(Domain::SlogCanGetTo(g, world, slog, 50, false));
    EXPECT_TRUE(Domain::SlogCanGetTo(g, world, slog, 200, false));
    world.mSwitches[5] = 1;
    EXPECT_TRUE(Domain::SlogCanGetTo(g, world, slog, 50, false));
}

namespace Bot
{
void MarkSlogPens(NavInput* in, World& world, bool bones);
}

// The stretch of floor a Slog behind a shut slam door would be after him on is not shut by it: the stretch knows its gates with no profile and no flag.
TEST(BotSlog, AStretchKnowsTheSlamDoorsAcrossItWhateverIsBeingDone)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = false;
    in.mLines.push_back(Line(0, 100, 749, 100, 0));
    NavFeature door = Feature(FeatureKind::eBarrier, 450, 60, 470, 100);
    door.mSolid = true;
    door.mSwitch = 5;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    World world;
    world.mOpenGatesPen = false;
    Entity slog = MakeEntity(EntityKind::eSlog, 7, 290, 76, 314, 100);
    slog.mInputs[2] = 100;
    slog.mInputs[3] = 374;
    slog.mInputs[4] = 100;
    world.mEntities.push_back(slog);
    MarkSlogPens(&in, world, true);
    ASSERT_FALSE(world.mSlogFloors.empty());
    EXPECT_EQ(world.mSlogFloors[0].mGates.size(), 1u);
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

// Zulag 9's walker of 1412..1562 (any: stuck, 49-56 deaths at 1337,980): the Slig's own place is on the screen from 1500, the cell it is flown at from on the one before, and
// its beat crosses the edge: it sees that cell. A beat on one screen is that screen only.
TEST(BotDomain, ASligWalksOnEveryScreenItsBeatCrosses)
{
    NavInput in;
    in.mLines.push_back(Line(0, 984, 3000, 984, 0));
    NavGraph g;
    g.Build(in);
    Entity slig = MakeEntity(EntityKind::eSlig, 9010, 1524, 960, 1548, 984);
    slig.mBeatMin = 1412;
    slig.mBeatMax = 1562;
    EXPECT_TRUE(Domain::SligWalksOnScreenOf(g, slig, 1337, 980));
    EXPECT_TRUE(Domain::SligWalksOnScreenOf(g, slig, 1537, 980));
    EXPECT_FALSE(Domain::SligWalksOnScreenOf(g, slig, 1037, 980));
    slig.mBeatMin = 1512;
    EXPECT_FALSE(Domain::SligWalksOnScreenOf(g, slig, 1337, 980));
}

// Zulag 9's third office (any): the Slig lever 9015's spawner drops is seen on the floor of lever 9006, and the Glukkon has it pull the lever: the Slig is one of those seen
// awake on that floor and screen, whatever is being done.
TEST(BotGlukkon, ASligSeenOnTheLeversFloorIsOneItCanBeToldToPull)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 600, 300, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SligAt seen;
    seen.mX = 340;
    seen.mY = 300;
    world.mSligs.push_back(seen);
    SligAt asleep = seen;
    asleep.mAsleep = true;
    SligAt otherFloor = seen;
    otherFloor.mY = 100;
    world.mSligs.push_back(asleep);
    world.mSligs.push_back(otherFloor);
    const Entity lever = MakeEntity(EntityKind::eLever, 9006, 300, 276, 324, 300);
    const std::vector<s32> xs = Domain::SligsSeenOnTheFloorOf(g, world, lever);
    ASSERT_EQ(xs.size(), 1u);
    EXPECT_EQ(xs[0], 340);
}

// The Brewery's path 14 (Zulag 14; AE `any`, 2 of 6 left): the lock opened with one of the Sligs it was to kill alive is not "done": the action's result is the lock open
// and those Sligs gone. A lost Slig with one alive is a failure that says who is alive, so that the plan calls the next Slig.
TEST(BotSligLock, TheKillPartIsDoneOnlyWithTheSligsGone)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 8005, 100, 76, 124, 100));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 8006, 200, 76, 224, 100));
    const std::vector<u32> kill{8005, 8006};
    EXPECT_EQ(SligLockTask::KillsAlive(world, kill).size(), 2u);
    world.mEntities[0].mGone = true;
    ASSERT_EQ(SligLockTask::KillsAlive(world, kill).size(), 1u);
    EXPECT_EQ(SligLockTask::KillsAlive(world, kill)[0], 8006u);
    world.mFleechKilled.insert(8006);
    EXPECT_TRUE(SligLockTask::KillsAlive(world, kill).empty());
}

// The spawner's switch as the game has it, for every profile: with its gate opened for good the switch the bot kept said "on" and the lever was never pulled again.
TEST(BotSligLock, TheSwitchOfASpawnerIsReadAsTheGameHasIt)
{
    World world;
    world.mGatesGone[7] = 1;
    world.mSwitches[7] = 0;
    EXPECT_EQ(world.Switch(7), 1);
    EXPECT_FALSE(SligLockTask::SpawnerSwitchOn(world, 7));
    world.mSwitches[7] = 1;
    EXPECT_TRUE(SligLockTask::SpawnerSwitchOn(world, 7));
}

// FeeCo's path 3 (AE `any`, 15 of 24 starts left): the run of crossings that want him unseen is one go, with no stop to think at the end of each,
// in every profile. Under `any` he stopped after every crossing and the power (95 frames and its fade) ran out before the Sligs of the floor.
TEST(BotUnseen, TheCrossingsThatWantHimUnseenAreOneGoInEveryProfile)
{
    Goap::Action wants;
    wants.mPre.push_back({Key::kInvisNow, 1});
    Goap::Action plain;
    for (const bool saves : {true, false})
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = true;
        BotTestAccess::Set(bot, in, saves, 0, 0);
        World& world = BotTestAccess::TheWorld(bot);
        world.mInvisible = true;
        EXPECT_TRUE(BotTestAccess::UnseenRunWanted(bot, wants)) << "saves " << saves;
        EXPECT_FALSE(BotTestAccess::UnseenRunWanted(bot, plain)) << "saves " << saves;
        world.mInvisible = false;
        world.mInvisCharge = true;
        EXPECT_TRUE(BotTestAccess::UnseenRunWanted(bot, wants)) << "saves " << saves;
        world.mInvisCharge = false;
        EXPECT_FALSE(BotTestAccess::UnseenRunWanted(bot, wants)) << "saves " << saves;
    }
}

// How long he is unseen, measured in the game (a tree with GetInvisible in dump_state, FeeCo depot path 3, `invisible out` at frame 0, `invisible in`
// at frame 97 for the 95 frame power of its Ghost Lock, one dump_state a frame): GetInvisible was false on frame 1, true from frame 2, and false again
// on frame 284: one frame to start, the 95 of the power, a frame to notice it is over, the fade back, a frame to clear it.
TEST(BotUnseen, TheFadeBackIsPartOfTheTimeHeIsUnseen)
{
    const s32 power = 95;
    EXPECT_EQ(1 + power + 1 + InvisibleEffect::kFadeBackFrames + 1, 284);
    EXPECT_EQ(InvisibleEffect::kFadeBackFrames, 31 * 6);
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
            in.mIsAe = ae;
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

// ---- Bot/Facts/Throws: what a thrown thing does in AO, from the game's own code ----

// The speeds are the game's table, both ways
TEST(BotFactsThrows, TheSpeedsOutOfTheHandAreTheGamesTableForEveryAim)
{
    for (s32 aim = 0; aim < Throws::kAims; aim++)
    {
        EXPECT_EQ(Throws::OutOfTheHand(aim).mX, kThrowVelocities[aim].mX) << aim;
        EXPECT_EQ(Throws::OutOfTheHand(aim).mY, kThrowVelocities[aim].mY) << aim;
    }
    EXPECT_EQ(Throws::Gravity(), kThrowableGravity);
    EXPECT_EQ(Throws::Countdown(), ::Grenade::kExplodeCountdown);
}

// A rock that comes down on a floor slower than 5 does not bounce: it goes on down and is gone
TEST(BotFactsThrows, ARockThatComesDownSlowlyFallsAwayThroughTheFloor)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(0, 300, 760, 300, 0));
    // down, from a floor: one bounce, then too slow
    const Throws::Path down = Throws::Fly(in, Throws::Kind::eRock, 3, 462, 300, false, false, 60);
    EXPECT_EQ(down.mEnd, Throws::End::eFallsAway);
    EXPECT_GE(down.mMet.size(), 1u);
}

// A grenade bursts when its fuse has run down, wherever it is by then, and comes to rest in between
TEST(BotFactsThrows, AGrenadeBurstsWhenItsFuseHasRunDown)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(0, 300, 760, 300, 0));
    const Throws::Path path = Throws::Fly(in, Throws::Kind::eGrenade, 2, 462, 300, false, true, 200, 90);
    EXPECT_EQ(path.mEnd, Throws::End::eBursts);
    // 90 counted (one point for the hand, one for each frame): the frame it came to rest on is not counted
    EXPECT_EQ(path.mPoints.size(), 92u);
    EXPECT_GE(path.mMet.size(), 2u);
    // a shorter fuse bursts sooner, in the air
    const Throws::Path shorter = Throws::Fly(in, Throws::Kind::eGrenade, 2, 462, 300, false, false, 200, 5);
    EXPECT_EQ(shorter.mEnd, Throws::End::eBursts);
    EXPECT_EQ(shorter.mPoints.size(), 6u);
    EXPECT_LT(shorter.mPoints.back().mY, 300);
}

// Meat stays where it comes down, on the game's grid
TEST(BotFactsThrows, MeatLandsOnTheFloorOnTheGrid)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(0, 300, 760, 300, 0));
    const Throws::Path path = Throws::Fly(in, Throws::Kind::eMeat, 2, 462, 300, false, true, 100);
    EXPECT_EQ(path.mEnd, Throws::End::eLands);
    // (the game puts it on the floor to a fraction under it: 299.98)
    EXPECT_GE(path.mPoints.back().mY, 299);
    EXPECT_LE(path.mPoints.back().mY, 300);
    EXPECT_EQ(SnapToXGrid_AO(FP_FromInteger(1), path.mPoints.back().mX), path.mPoints.back().mX);
    // thrown at a wall on its left it comes back off it
    in.mLines.push_back(Line(300, 140, 300, 299, 1));
    const Throws::Path wall = Throws::Fly(in, Throws::Kind::eMeat, 2, 462, 300, false, true, 100);
    EXPECT_EQ(wall.mEnd, Throws::End::eLands);
    EXPECT_GT(wall.mPoints.back().mX, 300);
}

// What a thing meets besides the map: asked after each frame, answered with a box, the body bounces off it as the game's
// OnCollision does, and the path from there is not the pure one
TEST(BotFactsThrows, AThingMetOnTheWayBouncesTheBodyOffAndIsNoted)
{
    NavInput in;
    in.mIsAe = false;
    in.mLines.push_back(Line(0, 300, 760, 300, 0));
    const Throws::Path pure = Throws::Fly(in, Throws::Kind::eRock, 2, 462, 300, false, false, 12);
    // a box across the rock's way, from beside it
    const Throws::Question ask = [](s32 frame, const Throws::Point&) -> std::optional<Throws::Meeting>
    {
        if (frame == 3)
        {
            return Throws::Meeting{77, {520, 140, 530, 300}};
        }
        return std::nullopt;
    };
    const Throws::Path met = Throws::Fly(in, Throws::Kind::eRock, 2, 462, 300, false, false, 12, Throws::Countdown(), &ask);
    ASSERT_EQ(met.mHit.size(), 1u);
    ASSERT_GT(met.mPoints.size(), 8u);
    ASSERT_GT(pure.mPoints.size(), 8u);
    EXPECT_EQ(met.mHit[0].mId, 77);
    EXPECT_EQ(met.mHit[0].mFrame, 3);
    // before the meeting the same, after it it goes back
    EXPECT_EQ(met.mPoints[2].mX, pure.mPoints[2].mX);
    EXPECT_LT(met.mPoints[8].mX, pure.mPoints[8].mX);
    // asked of a grenade it bounces off the same way
    const Throws::Path grenade = Throws::Fly(in, Throws::Kind::eGrenade, 2, 462, 300, false, false, 12, 90, &ask);
    ASSERT_EQ(grenade.mHit.size(), 1u);
    EXPECT_EQ(grenade.mHit[0].mId, 77);
}

// Every kind, every aim, both ways, as the real game threw it (tests/ThrowsGameData.hpp: frame by frame x and y of what
// automation's record_frames wrote of each flight), against Throws::Fly over the same lines
TEST(BotFactsThrows, EveryFlightIsTheOneTheGameRecorded)
{
    NavInput in;
    in.mIsAe = false;
    for (const ThrowsGameLine& line : kThrowsGameLines)
    {
        in.mLines.push_back(Line(line.mX1, line.mY1, line.mX2, line.mY2, line.mType));
    }
    for (const ThrowsGameFlight& flight : kThrowsGameFlights)
    {
        const Throws::Kind kind = flight.mKind == 0 ? Throws::Kind::eRock : flight.mKind == 1 ? Throws::Kind::eGrenade : Throws::Kind::eMeat;
        const Throws::Path path = Throws::Fly(in, kind, flight.mAim, 1464, 313, false, flight.mLeft, flight.mCount - 1);
        s32 compared = 0;
        for (std::size_t i = 0; i < path.mPoints.size() && static_cast<s32>(i) < flight.mCount; i++)
        {
            const f64 gameX = flight.mXY[i * 2] / 10000.0;
            const f64 gameY = flight.mXY[i * 2 + 1] / 10000.0;
            if (std::abs(path.mExact[i].mX - gameX) > 0.001 || std::abs(path.mExact[i].mY - gameY) > 0.001)
            {
                ADD_FAILURE() << flight.mName << " frame " << i << ": game " << gameX << "," << gameY << " bot " << path.mExact[i].mX << "," << path.mExact[i].mY;
                break;
            }
            compared++;
        }
        // (a rock that falls on through a floor, a grenade that bursts, meat that lands: the flight is shorter than the game's rows)
        EXPECT_GT(compared, 8) << flight.mName;
    }
}

// A grenade's fuse, as the game ran it: it is counted from the frame the grenade is made (picked up), that frame and the one it
// is thrown on both counted (made on 64, thrown on 76: 13 counted), and its explosion appears on the frame the recording shows
// (154 = 64 + 90, the frame it came to rest on not counted)
TEST(BotFactsThrows, AGrenadeBurstsOnTheFrameTheGameBurstItsFuse)
{
    NavInput in;
    in.mIsAe = false;
    for (const ThrowsGameLine& line : kThrowsGameLines)
    {
        in.mLines.push_back(Line(line.mX1, line.mY1, line.mX2, line.mY2, line.mType));
    }
    s32 checked = 0;
    for (const ThrowsGameFlight& flight : kThrowsGameFlights)
    {
        if (flight.mKind != 1 || flight.mBurst < 0)
        {
            continue;
        }
        const Throws::Path path = Throws::Fly(in, Throws::Kind::eGrenade, flight.mAim, 1464, 313, false, flight.mLeft, 200, Throws::Countdown() - flight.mHeld - 1);
        EXPECT_EQ(path.mEnd, Throws::End::eBursts) << flight.mName;
        EXPECT_EQ(static_cast<s32>(path.mPoints.size()) - 1, flight.mBurst) << flight.mName;
        checked++;
    }
    EXPECT_EQ(checked, 10);
}

