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

// The Brewery's path 15, Secret 27: a way along a floor of walking Sligs is seen only when one of them can be on his
// screen facing him while he is out of the shadows, whatever the lengths of its pauses from their least up
// A Slig's pause at the end of its beat is no longer than the longest the map gives it (Slig::PauseALittle): stood at its
// right end facing him as he comes onto its screen later, it has turned and walked off by then; with no longest known it
// may still be standing there.
TEST(BotTasks, AFloorLegKnowsTheLongestPauseOfASlig)
{
    const auto camOf = [](s32 x) { return x / 375; };
    GoToTask::FloorSlig f;
    f.mSlig.mX = 1250;
    f.mSlig.mY = 460;
    f.mSlig.mFacingLeft = false;
    f.mSlig.mMotion = 0;
    f.mSlig.mPauseLeftNow = 5;
    f.mSlig.mPauseLeft = 10;
    f.mSlig.mPauseRight = 10;
    f.mLeftEnd = f.mLeftSoon = 300;
    f.mRightEnd = f.mRightSoon = 1250;
    GoToTask::FloorLeg leg;
    leg.mFromX = 1700;
    leg.mToX = 1400;
    EXPECT_GE(GoToTask::FloorLegSeen({f}, leg, camOf), 0);
    f.mSlig.mPauseLeftMax = 20;
    f.mSlig.mPauseRightMax = 20;
    EXPECT_EQ(GoToTask::FloorLegSeen({f}, leg, camOf), -1);
}

// The Brewery's path 15, Secret 27: a run is heard by a Slig of his screen with its back to him, a sneak is not
TEST(BotTasks, AFloorLegAtARunIsHeardOnTheSligsScreen)
{
    const auto camOf = [](s32 x) { return x / 375; };
    GoToTask::FloorSlig f;
    f.mSlig.mX = 1300;
    f.mSlig.mY = 460;
    f.mSlig.mFacingLeft = true;
    f.mSlig.mMotion = 2;
    f.mSlig.mPauseLeft = 30;
    f.mSlig.mPauseRight = 30;
    f.mSlig.mPauseLeftMax = 30;
    f.mSlig.mPauseRightMax = 30;
    f.mLeftEnd = f.mLeftSoon = 300;
    f.mRightEnd = f.mRightSoon = 1420;
    GoToTask::FloorLeg leg;
    leg.mFromX = 1480;
    leg.mToX = 1400;
    EXPECT_EQ(GoToTask::FloorLegSeen({f}, leg, camOf), -1);
    leg.mNoisy = true;
    leg.mSpeed100 = 625;
    EXPECT_GE(GoToTask::FloorLegSeen({f}, leg, camOf), 0);
    // (off its screen, unheard)
    GoToTask::FloorLeg far;
    far.mFromX = 2000;
    far.mToX = 1550;
    far.mNoisy = true;
    far.mSpeed100 = 625;
    EXPECT_EQ(GoToTask::FloorLegSeen({f}, far, camOf), -1);
}

TEST(BotTasks, AFloorLegIsSeenOnlyWhenASligCanFaceHimOnHisScreen)
{
    const auto camOf = [](s32 x) { return x / 375; };
    const auto slig = [](s32 x, bool left, s32 motion, s32 pauseNow)
    {
        GoToTask::FloorSlig f;
        f.mSlig.mX = x;
        f.mSlig.mY = 460;
        f.mSlig.mFacingLeft = left;
        f.mSlig.mMotion = motion;
        f.mSlig.mPauseLeftNow = pauseNow;
        f.mSlig.mPauseLeft = 30;
        f.mSlig.mPauseRight = 30;
        f.mLeftEnd = f.mLeftSoon = 537;
        f.mRightEnd = f.mRightSoon = 887;
        return f;
    };
    GoToTask::FloorLeg on;
    on.mFromX = 862;
    on.mToX = 1237;
    // (walking away from him to its left end: it turns and is back on his screen after he is off it)
    EXPECT_EQ(GoToTask::FloorLegSeen({slig(600, true, 2, 0)}, on, camOf), -1);
    // (walking his way: on his screen, facing him, before he is off it)
    EXPECT_GE(GoToTask::FloorLegSeen({slig(600, false, 2, 0)}, on, camOf), 0);
    GoToTask::FloorLeg in;
    in.mFromX = 537;
    in.mToX = 862;
    // (stood at its right end facing on, its pause long enough: his back to him all the way; ready to turn: seen)
    EXPECT_EQ(GoToTask::FloorLegSeen({slig(887, false, 0, 200)}, in, camOf), -1);
    EXPECT_GE(GoToTask::FloorLegSeen({slig(887, false, 0, 0)}, in, camOf), 0);
    // (in the shadow he gets to he is not seen; at the end of the floor in the open he is)
    GoToTask::FloorLeg stay = in;
    EXPECT_EQ(GoToTask::FloorLegSeen({slig(887, false, 0, 150)}, stay, camOf), -1);
    stay.mAfter = 400;
    EXPECT_GE(GoToTask::FloorLegSeen({slig(887, false, 0, 150)}, stay, camOf), 0);
    // (one not seen yet, where the map starts it: there once he is on its screen, walking off the way it faces: not
    // there at all while he stays off it; back from the end of its beat after he is in the shadow, or on him if he stays
    // out)
    GoToTask::FloorSlig unseen = slig(1040, false, 0, 0);
    unseen.mUnseen = true;
    unseen.mLeftEnd = 537;
    unseen.mLeftSoon = 890;
    unseen.mRightSoon = 1190;
    unseen.mRightEnd = 1640;
    GoToTask::FloorLeg near;
    near.mFromX = 400;
    near.mToX = 537;
    near.mAfter = 400;
    EXPECT_EQ(GoToTask::FloorLegSeen({unseen}, near, camOf), -1);
    near.mFromX = 700;
    near.mToX = 862;
    near.mAfter = 0;
    EXPECT_EQ(GoToTask::FloorLegSeen({unseen}, near, camOf), -1);
    near.mAfter = 200;
    EXPECT_GE(GoToTask::FloorLegSeen({unseen}, near, camOf), 0);
    // (where it stops at the end of its beat is anywhere from mRightSoon to mRightEnd: stood at 862 as he leaves 537 for
    // the shadow there, one that walks on to 887 still has its back to him when he gets there; one that may stop at 840
    // can turn before)
    GoToTask::FloorSlig early = slig(560, false, 2, 0);
    early.mSlig.mPauseRight = 25;
    EXPECT_EQ(GoToTask::FloorLegSeen({early}, in, camOf), -1);
    early.mRightSoon = 780;
    EXPECT_GE(GoToTask::FloorLegSeen({early}, in, camOf), 0);
}

// (AE, saving them, the Brewery's Zulag 2: #2004 at 1837,1140 on the floor of 1800..1975, talked to from 3 to 5 half cells
// off: the only such cell, 1887, is past the screen's edge at 1875, so any screen will do; at 1812 1862 is on its screen)
TEST(BotTasks, DISABLED_AMudokonIsTalkedToFromTheNextScreenWhenItsOwnHasNoPlace)
{
    Bot::NavInput in;
    in.mLines.push_back(Line(1800, 1140, 1975, 1140, 0));
    Bot::NavGraph nav;
    nav.Build(in);
    const s32 at1837 = nav.NodeAt(1837, 1140, false);
    const s32 at1812 = nav.NodeAt(1812, 1140, false);
    ASSERT_GE(at1837, 0);
    ASSERT_GE(at1812, 0);
    EXPECT_EQ(Bot::GoToTask::TalkCamera(nav, at1837, 3, 5, 0, -1), -1);
    EXPECT_EQ(Bot::GoToTask::TalkCamera(nav, at1812, 3, 5, 0, -1), nav.CameraOf(1812, 1135));
}

TEST(BotTasks, AnAoTrapDoorsLeverIsTimedByItsOwnSligOnly)
{
    EXPECT_TRUE(Bot::SligDropTask::Tracks(7011, 7011, true));
    EXPECT_FALSE(Bot::SligDropTask::Tracks(7012, 7011, true));
    EXPECT_TRUE(Bot::SligDropTask::Tracks(0, 7011, true));
    // AE and `any`: every Slig of the door's floor, as before
    EXPECT_TRUE(Bot::SligDropTask::Tracks(7012, 7011, false));
}

TEST(BotTries, NothingToDoWithNoTaskAndNoPlanIsStuckAtOnceNotTriedAtOtherTimings)
{
    EXPECT_FALSE(::Bot::Bot::TryLadderHelps(true, false, StuckWhy::eNoPlan));
    EXPECT_TRUE(::Bot::Bot::TryLadderHelps(true, true, StuckWhy::eNoPlan));
    EXPECT_TRUE(::Bot::Bot::TryLadderHelps(true, false, StuckWhy::eOther));
    EXPECT_TRUE(::Bot::Bot::TryLadderHelps(false, false, StuckWhy::eNoPlan));
}

TEST(BotTries, AnActionThatFailedTwiceTheSameWayFromTheSameCellIsStuckNotPlannedAgain)
{
    EXPECT_FALSE(::Bot::Bot::SameFailureAgain(0));
    EXPECT_FALSE(::Bot::Bot::SameFailureAgain(1));
    EXPECT_TRUE(::Bot::Bot::SameFailureAgain(2));
    EXPECT_TRUE(::Bot::Bot::SameFailureAgain(3));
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

TEST(BotTasks, DISABLED_CrouchedUnderAFlyingMineAtALedgesEndHeRollsOffIt)
{
    NavInput in;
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

TEST(BotLossRewind, AFlyingSligLostWithItsSpawnerOffIsRewoundOnlyWhenItCostsMudokons)
{
    ASSERT_TRUE(::Bot::Bot::LossCostsMudokons(0, 5, 0, 8));
    ASSERT_FALSE(::Bot::Bot::LossCostsMudokons(2, 2, 0, 8));
    ASSERT_FALSE(::Bot::Bot::LossCostsMudokons(0, 5, 8, 8));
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

TEST(BotCheckpoint, NoCheckpointIsTakenWhileATaskHoldsThem)
{
    EXPECT_TRUE(::Bot::Bot::CheckpointsHeld(100, 102));
    EXPECT_TRUE(::Bot::Bot::CheckpointsHeld(102, 102));
    EXPECT_FALSE(::Bot::Bot::CheckpointsHeld(103, 102));
    EXPECT_FALSE(::Bot::Bot::CheckpointsHeld(0, 0));
    EXPECT_FALSE(::Bot::Bot::CheckpointsHeld(100, 0));
}

TEST(BotMemory, SligsSeenToTurnGoBackWithTheSave)
{
    ::Bot::Bot bot;
    BotTestAccess::NoteSligTurned(bot, 5001, 7);
    ASSERT_TRUE(BotTestAccess::SligNoted(bot, 5001, 7));
    BotTestAccess::PutBlankMemoryBack(bot);
    EXPECT_FALSE(BotTestAccess::SligNoted(bot, 5001, 7));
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

TEST(BotTasks, AFollowerBehindAShutDoorIsShutAwayInAnyLevel)
{
    NavInput in;
    World world;
    Zulag13Doors(in, world);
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
        EXPECT_FALSE(RescueTask::ShrykullGroup(world, nullptr));
        EXPECT_FALSE(RescueTask::ShrykullGroup(world, &worker));
        EXPECT_FALSE(RescueTask::ShrykullGroup(world, &none));
        EXPECT_TRUE(RescueTask::ShrykullGroup(world, &shry));
    }
}

TEST(BotTasks, TheStandForALeversPullIsClearOfTheMinesToo)
{
    EXPECT_EQ(GoToTask::LeverDwell(10, true), 22);
    EXPECT_EQ(GoToTask::LeverDwell(30, true), 34);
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
    in.mSaves = true;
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

// Rupture Farms' path 15, Secret Area A: crouched at 1339,797 to roll under the saw of 1347..1373 on the way to #15016 at 1489,
// RecruitTask stood him up again each time (the Mudokon within 250), and he crouched and stood every 23 frames for 4,000.
TEST(BotTasks, RecruitStaysDownWhileItsWayRollsUnderADrill)
{
    EXPECT_TRUE(RecruitTask::StandsUpByMud(true, true, true, false, false, false));
    EXPECT_FALSE(RecruitTask::StandsUpByMud(true, true, true, false, false, true));
    EXPECT_FALSE(RecruitTask::StandsUpByMud(false, false, false, false, false, false));
    EXPECT_FALSE(RecruitTask::StandsUpByMud(true, true, false, false, false, false));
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
    MakeSpawnedSligWorld(w, true, false);
    EXPECT_EQ(GrenadeSligTask::LiveFloorY(w.in, w.world, w.world.mEntities[1]), 1174);
    // (not let out: where the map has it)
    SpawnedSligWorld shut;
    MakeSpawnedSligWorld(shut, false, false);
    EXPECT_EQ(GrenadeSligTask::LiveFloorY(shut.in, shut.world, shut.world.mEntities[1]), 1083);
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

// A death with no save of the bot's own is waited out for the game's restart, then it is stuck.
TEST(BotDeath, ADeathWithNoCheckpointGoesOnFromTheGamesRestart)
{
    EXPECT_TRUE(::Bot::Bot::WaitsForTheGamesRestart(false, 1));
    EXPECT_TRUE(::Bot::Bot::WaitsForTheGamesRestart(false, 20));
    EXPECT_FALSE(::Bot::Bot::WaitsForTheGamesRestart(false, 21));
    EXPECT_FALSE(::Bot::Bot::WaitsForTheGamesRestart(true, 1));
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

// An AE Slig that walks a beat (here 137..237, the throws in this flat room going further than the real room's) over a floor with a shadow at its left end, an orb on the screen and the boom machine's button inside
// the beat: one for a grenade, from the shadow of its own floor only, with a throw that covers the beat. With no orb, or the machine
// off its floor: none, as before.
// A save made with a Slig awake on his screen is only taken in cover: a hidden cell, or off the height of the Slig.
TEST(BotCheckpoint, Checkpoint_AWatchedSaveOnlyInCover)
{
    SligAt slig = BoomSlig(150, true, 2);
    const std::vector<const SligAt*> awake = {&slig};
    EXPECT_FALSE(::Bot::Bot::SaveWaitsForCover(true, false, false, 1240, false, awake));
    EXPECT_FALSE(::Bot::Bot::SaveInCover(false, 1240, false, awake));
    EXPECT_TRUE(::Bot::Bot::SaveInCover(true, 1240, false, awake));
    EXPECT_TRUE(::Bot::Bot::SaveInCover(false, 1140, false, awake));
    // none awake: any
    EXPECT_TRUE(::Bot::Bot::SaveInCover(false, 1240, false, {}));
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
// The cell Mudokons that wait on a floor over his are fetched to: 36 or more past the end they walk off, the way they walk
TEST(BotErrand, DISABLED_FetchedToACellBeyondTheEndTheyWalkOff)
{
    NavInput in;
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

// AO save_all: every Mudokon saved is named in the log, the led one and those who go into the open portal by themselves
TEST(BotLog, ARescueNamesEveryMudokonThatWentThrough)
{
    NavInput in;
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

// AE save_all: every Mudokon saved is named in the log, the led one and those who go into the open portal by themselves
TEST(BotLog, ARescueNamesEveryMudokonThatWentThroughInAE)
{
    NavInput in;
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
