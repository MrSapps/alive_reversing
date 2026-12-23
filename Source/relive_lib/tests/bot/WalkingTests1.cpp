#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Facts/Throws.hpp"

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

// AO: before the hop into an open bird portal he is sent two cells off it; where a hole is there, none (hopped into from three off). The
// Rupture Farms return's path 15: the portal of 7471..7495 at the end of the floor of 7408..7508, the hole of 7533, the floor of
// 7558 he chants from: sent to 7533 he turned back over the hole for good.
TEST(BotGoTo, DISABLED_AnAoPortalIsHoppedIntoFromThreeCellsOffWhereAHoleIsTwoOff)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(7400, 793, 7520, 793, 0));
    in.mLines.push_back(Line(7545, 793, 7790, 793, 0));
    NavGraph g;
    g.Build(in);
    EXPECT_EQ(GoToTask::PortalHopX(g, 7483, 1, 793, false), -1);
    // (a whole floor: two cells off, as before)
    NavInput whole = in;
    whole.mLines.clear();
    whole.mLines.push_back(Line(7400, 793, 7790, 793, 0));
    NavGraph gw;
    gw.Build(whole);
    EXPECT_EQ(GoToTask::PortalHopX(gw, 7483, 1, 793, false), 7533);
    // The way into it: from the cells of the floor past the hole too (he lands there from the hop over it), not on a whole floor
    const auto portalFrom = [](NavInput input, s32 x)
    {
        NavFeature portal = Feature(FeatureKind::ePortal, 7471, 776, 7495, 800);
        portal.mDir = 1;
        portal.mCamera = 13;
        portal.mDestCamera = 6;
        input.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 7497, 300, 7521, 324);
        out.mCamera = 6;
        input.mFeatures.push_back(out);
        input.mLines.push_back(Line(7300, 316, 7700, 316, 0));
        NavGraph graph;
        graph.Build(input);
        bool found = false;
        for (const NavEdge& e : graph.Edges())
        {
            found = found || (e.mKind == EdgeKind::ePortal && graph.Nodes()[e.mFrom].mX == x && graph.Nodes()[e.mFrom].mY == 793);
        }
        return found;
    };
    EXPECT_TRUE(portalFrom(in, 7558));
    EXPECT_TRUE(portalFrom(in, 7508));
    EXPECT_TRUE(portalFrom(in, 7483));
    EXPECT_TRUE(portalFrom(whole, 7533));
    EXPECT_FALSE(portalFrom(whole, 7508));
    EXPECT_FALSE(portalFrom(whole, 7483));
    // (AE: as ever)
    NavInput ae = in;
    EXPECT_FALSE(portalFrom(ae, 7508));
}

TEST(BotPilot, MoveToEndsInTheCell)
{
    FakeAbe abe;
    EXPECT_EQ(RunPrim(abe, Prim::MoveTo(212)), PilotStatus::eDone);
    EXPECT_EQ(abe.mState.mX, 212);
    EXPECT_EQ(abe.mState.mMove, Move::eIdle);
    // And back, which needs a turn
    EXPECT_EQ(RunPrim(abe, Prim::MoveTo(62)), PilotStatus::eDone);
    EXPECT_EQ(abe.mState.mX, 62);
    EXPECT_TRUE(abe.mState.mFacingLeft);
}

// (crouched where he can't stand, under a low ceiling: up held a while, then rolled towards the cell he goes to. The Rupture
// Farms return's path 12, carried on into the crawl at 2338 by a walk to 2313, up held for 3000 frames)
TEST(BotPilot, ACrouchThatCantStandRollsOnToTheCell)
{
    AbeState abe;
    abe.mX = 2338;
    abe.mY = 215;
    abe.mMove = Move::eCrouch;
    abe.mFacingLeft = true;
    abe.mValid = true;
    Pilot pilot;
    pilot.Start(Prim::MoveTo(2313), abe);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eUp));
    for (s32 i = 0; i < 25; i++)
    {
        bits = 0;
        pilot.Step(abe, bits);
    }
    EXPECT_EQ(bits, static_cast<u32>(Btn::eLeft));
}

TEST(BotPilot, MoveToAlreadyThereIsDoneAtOnce)
{
    FakeAbe abe;
    EXPECT_EQ(RunPrim(abe, Prim::MoveTo(15), 5), PilotStatus::eDone);
    EXPECT_EQ(abe.mState.mX, 12);
}

TEST(BotPilot, FaceTurnsAndStops)
{
    FakeAbe abe;
    EXPECT_EQ(RunPrim(abe, Prim::Face(true)), PilotStatus::eDone);
    EXPECT_TRUE(abe.mState.mFacingLeft);
    EXPECT_EQ(abe.mState.mX, 12);
    EXPECT_EQ(RunPrim(abe, Prim::Face(true), 3), PilotStatus::eDone);
}

TEST(BotPilot, WaitHoldsItsButtonsForItsFrames)
{
    Pilot pilot;
    FakeAbe abe;
    pilot.Start(Prim::Wait(3, Btn::eChant), abe.mState);
    u32 bits = 0;
    for (s32 i = 0; i < 3; i++)
    {
        EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
        EXPECT_EQ(bits, static_cast<u32>(Btn::eChant));
    }
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eDone);
    EXPECT_EQ(bits, 0u);
}

TEST(BotPilot, PressFailsWhenNothingHappens)
{
    FakeAbe abe;
    EXPECT_EQ(RunPrim(abe, Prim::Press(Btn::eAction, 5)), PilotStatus::eFailed);
}

TEST(BotPilot, ADeadAbeFailsWhateverIsRunning)
{
    FakeAbe abe;
    Pilot pilot;
    pilot.Start(Prim::MoveTo(500), abe.mState);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    abe.mState.mMove = Move::eDead;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eFailed);
    EXPECT_EQ(pilot.Why(), "dead");
    EXPECT_EQ(bits, 0u);
}

// Out of a well with the next move's buttons to hold: nothing while he goes in and flies, the buttons from when
// his feet touch, and done as soon as he is off (the game goes from the landing straight into the run then)
TEST(BotPilot, AWellLandsStraightIntoTheRunThatIsNext)
{
    FakeAbe abe;
    Pilot pilot;
    Prim press = Prim::Press(Btn::eUp);
    press.mAfter = Btn::eRight | Btn::eRun;
    pilot.Start(press, abe.mState);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eUp));
    // Into the well, still on the floor
    abe.mState.mMotion = 81;
    abe.mState.mMove = Move::eBusy;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    // Shot out
    abe.mState.mOnGround = false;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    // Down
    abe.mState.mOnGround = true;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eRight | Btn::eRun));
    abe.mState.mMove = Move::eRun;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eDone);
    EXPECT_EQ(bits, static_cast<u32>(Btn::eRight | Btn::eRun));
}

// With nothing to hold he lands, stands up, and only then is it done
TEST(BotPilot, AWellWithNothingNextEndsStanding)
{
    FakeAbe abe;
    Pilot pilot;
    pilot.Start(Prim::Press(Btn::eUp), abe.mState);
    u32 bits = 0;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    abe.mState.mMotion = 81;
    abe.mState.mMove = Move::eBusy;
    abe.mState.mOnGround = false;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    abe.mState.mOnGround = true;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    abe.mState.mMove = Move::eIdle;
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eRunning);
    EXPECT_EQ(pilot.Step(abe.mState, bits), PilotStatus::eDone);
    EXPECT_EQ(bits, 0u);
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

TEST(BotReflex, DISABLED_AWiredMudokonInTheNextCellWithNoEdgeToItIsNotGoneFor)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(200, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    const s32 cell = NavGraph::GridStep(false);
    const s32 a = g.NodeAt(12, 100, false);
    ASSERT_GE(a, 0);
    const NavGraph::EdgeCost none = nullptr;
    // Joined by the walk: the Mudokon one cell along is in reach
    EXPECT_TRUE(::Bot::Bot::WiredInReach(g, a, 12 + cell, 100, false, none));
    // Joined by no edge (a cell of the same floor with the walk between cut): its own cell is the one that counts
    const NavGraph::EdgeCost cut = [&](const NavEdge& e)
    {
        const NavNode& from = g.Nodes()[e.mFrom];
        const NavNode& to = g.Nodes()[e.mTo];
        return (from.mX <= 12) != (to.mX <= 12) ? -1 : e.mCost;
    };
    EXPECT_FALSE(::Bot::Bot::WiredInReach(g, a, 12 + cell, 100, false, cut));
    EXPECT_FALSE(::Bot::Bot::WiredInReach(g, a, 12 + 2 * cell, 100, false, cut));
}

TEST(BotBeatWay, ALowShadowOnASligsBeatIsRestedInCrouchedAndLeftBehindItsBack)
{
    bool started = false;
    // 48 over the floor, saving them in AO: the stretch ends in the zone and he crouches there
    EXPECT_TRUE(RestsCrouched(52, true, &started));
    EXPECT_TRUE(started);
    // 55 over it, stood cover: no crouch
    started = false;
    EXPECT_FALSE(RestsCrouched(45, true, &started));
    EXPECT_TRUE(started);
    // not saving them: today's steps
    started = false;
    EXPECT_FALSE(RestsCrouched(52, false, &started));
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

TEST(BotGoTo, DISABLED_TimedSligsClear_SligThatWaitsForANoiseIsNotWaitedFor)
{
    NavInput in;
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

TEST(BotGoTo, DISABLED_HopDown_QuietAskedForIsWhatTheWayNeeds)
{
    EXPECT_EQ(GoToTask::HopQuietAsked(30), 40);
    EXPECT_EQ(GoToTask::HopQuietAsked(0), 10);
    EXPECT_EQ(GoToTask::HopQuietAsked(500), 120);
    // the frames seen: up to the shadow, or off the floor
    NavInput in;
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

TEST(BotGoTo, DISABLED_TimedSligsClear_FromTheHang)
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

TEST(BotGoTo, DISABLED_TimedSligsClear_HopOntoTheSligsFloor)
{
    NavInput in;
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

TEST(BotGoTo, DISABLED_TimedWaitSpent_FailsNotGoes)
{
    NavInput in;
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

TEST(BotGoTo, DISABLED_TimedSligsClear_NotAskedToLeaveTheSligsOwnFloor)
{
    NavInput in;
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

TEST(BotGoTo, DISABLED_TimedSligsClear_ASligNeverSeenToTurnIsNotOnATimer)
{
    NavInput in;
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

TEST(BotGoTo, LedgeWaitEndsAfter1500AndGoesNotFails)
{
    EXPECT_TRUE(GoToTask::LedgeWaitOn(100, false, 9999));
    EXPECT_TRUE(GoToTask::LedgeWaitOn(100, true, 30));
    EXPECT_FALSE(GoToTask::LedgeWaitOn(100, true, 200));
    EXPECT_FALSE(GoToTask::LedgeWaitOn(1500, false, 10));
}

// AO, the Rupture Farms return's path 4: the Slig of 2638 shot at him as he ran past it, the claw on its screen let out the
// alarm of 41, and back onto that screen from the next one while it was on, the three Slig spawners of 41 made their Sligs as
// he came (one behind him) and he was shot. The way back is held on the last cell before that screen till the alarm ends.
TEST(BotGoTo, DISABLED_AoAlarmEntry_HeldOffTheScreenOfSpawnersAClawsAlarmIsLettingOut)
{
    NavInput in;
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
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(Domain::AlarmLetsOut(ae, world, cam), 0);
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

// AO, saving them: waiting for a saw to be clear of a follower's way, not under a saw himself. RuptureFarms' path 15, Secret A:
// he waited for #15016 at 1464 under the saw of 1447..1473 and it came down on him (en8, 3097), three times; 1439 is clear.
// AO, saving them: a walk that would end under a meat saw at work goes on past it along the same floor. RuptureFarms' path 15,
// Secret A: "Cross walk 1439,798->1464,798" into the cell under the saw of 1447..1473, the lever at 1489 the next step; stood
// at 1464 between the two, the saw had him three times.
TEST(BotGoTo, AnAoWalkEndingUnderAMeatSawGoesOnPastIt)
{
    NavInput in;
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
    const s32 past = ::Bot::Bot::PastSweptCells(g, world, true, under, 1414);
    ASSERT_NE(past, under);
    EXPECT_GT(g.Nodes()[past].mX, 1473);
    EXPECT_LE(g.Nodes()[past].mX, 1473 + 2 * NavGraph::GridStep(false));
    // (walked the other way, on the other side)
    EXPECT_LT(g.Nodes()[::Bot::Bot::PastSweptCells(g, world, true, under, 1514)].mX, 1447);
    // (not a cell clear of it, nor in a run that doesn't save them, nor with the saw stopped for good)
    const s32 clear = g.NodeAt(1414, 798, false);
    EXPECT_EQ(::Bot::Bot::PastSweptCells(g, world, true, clear, 1314), clear);
    EXPECT_EQ(::Bot::Bot::PastSweptCells(g, world, false, under, 1414), under);
    world.mSweeps[0].mWillStart = false;
    EXPECT_EQ(::Bot::Bot::PastSweptCells(g, world, true, under, 1414), under);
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

// AO save_all: once chased in a path (a pack of Paramites fed for a rescue is after him again as it has eaten: RescueTask notes it),
// a long floor is crossed at a run, not walked (Paramonian Temple path 2: walked 7683 to 7508 the pack got to the portal's screen)
// AO save_all: with a pack of Paramites up and about on his floor (eating the meat thrown for them, not chasing), the way to an open bird
// portal is a run into the running jump at its hop, not a walk and a stop: the meat is eaten in 220 frames from the first bite. Not with
// the pack still up its webs, one Paramite only, or in AE. The Paramonian Temple's path 2, Secret A: the way out after each rescue.
TEST(BotGoTo, DISABLED_WithAPackUpAndAboutOnHisFloorTheOpenPortalIsRunIntoAtAJump)
{
    const auto first = [](bool ae, s32 paramites, s32 brain)
    {
        ::Bot::Bot bot;
        NavInput in;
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
TEST(BotGoTo, DISABLED_WithAPackUpAndAboutAWalkToACellShortOfTheOpenPortalIsRunOnIntoItsJump)
{
    const auto first = [](bool ae, s32 paramites, s32 brain)
    {
        ::Bot::Bot bot;
        NavInput in;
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

// AO save_all: let out by a bird portal on the floor of a pack up and about, the meat is thrown towards the pack, whichever way he goes on: they go for
// it before they reach him. A throw the other way that comes down 2 cells off did not leave this side unasked. Not with one Paramite, not with the pack
// on the other side of what a throw reaches. The temple's third trip: thrown left, 50 off, with the pack coming from the right.
TEST(BotGoTo, TheArrivalThrowIsTowardsThePackWhicheverWayHeGoesOn)
{
    const auto side = [](s32 paramites, s32 packX)
    {
        NavInput in;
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
// where he landed. Not for a walk, not with one Paramite, not on another floor.
TEST(BotGoTo, LandedOutOfAPortalOnAPacksFloorTheStepIsDone)
{
    const auto done = [](EdgeKind kind, s32 paramites, bool otherFloor)
    {
        NavInput in;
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
        return GoToTask::DoneOnLanding(g, world, kind, cur, built, true);
    };
    EXPECT_TRUE(done(EdgeKind::ePortal, 2, false));
    EXPECT_FALSE(done(EdgeKind::eWalk, 2, false));
    EXPECT_FALSE(done(EdgeKind::ePortal, 1, false));
    EXPECT_FALSE(done(EdgeKind::ePortal, 2, true));
}

// AO save_all: with a pack up and about on his floor a way that a sleeper's ears would have him sneak is run, not sneaked: no stopping to walk. A sleeper alone is sneaked
// past still. The Paramonian Temple's path 2: the pack's meal is 220 frames.
TEST(BotGoTo, WithAPackUpAndAboutOnHisFloorASleepersEarsDoNotHaveHimSneak)
{
    const auto gait = [](s32 paramites)
    {
        ::Bot::Bot bot;
        NavInput in;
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
