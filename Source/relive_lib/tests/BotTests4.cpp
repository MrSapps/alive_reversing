#include "BotTestsShared.hpp"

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
    EXPECT_TRUE(ShrykullTask::ZapCutsIn(nullptr, 101));
    const ShrykullTask further(82);
    EXPECT_TRUE(ShrykullTask::ZapCutsIn(&further, 101));
    const ShrykullTask here(101);
    EXPECT_FALSE(ShrykullTask::ZapCutsIn(&here, 101));
    const ShrykullTask ring(82, true);
    EXPECT_FALSE(ShrykullTask::ZapCutsIn(&ring, 101));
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
