#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Actions/Mudokons/Table.hpp"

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

// RFR4: a rescue given up because the reflex off a floor turned him back from it three times is tried once more on coming back
// into the path, as one given up for killing him is (Bot::RetryGiveUpsHere): what turned him back, a Slig walking the floor the
// lead goes down onto, is elsewhere by then. The Rupture Farms return's path 4: #5006's lead down off 2588,675 run from the
// Slig of 2363..2538 three times, given up, and on the next visit from path 8 "can't be had from here"; a few frames
// earlier or later the same lead failed without the give-up and went through on that visit.
TEST(BotAoSaves, ARescueTheFleeTurnedHimBackFromIsTriedAgainBackInThePath)
{
    NavInput in;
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

// A Slig taken over is not walked off a ledge's end where it comes down on a mine: it lands two cells out from the hoist's
// bottom at a walk, so a mine there blows it up and those by it; at a run it lands three out, past it (the Rupture Farms
// return's path 16: off 3562,1174 at a walk it came down at 3512 on the mine of 3501..3525, which killed it and Mudokon#10005)
TEST(BotAoSaves, ASligIsRunOffALedgesEndPastAMineWhereItWouldLandWalking)
{
    const auto build = [](s32 floorEnd, std::vector<s32> mines)
    {
        NavInput in;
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

// AO, saving them: a rescue or a kill given up where it was gone to because a Slig that can't be taken over watches it and never
// leaves its screen, with its goal set out on from another screen, is taken back to before the goal was set out on, as a death
// there would have been. The Stock Yards' path 3: #7010's, through the portal of 4561,795 to 290,314; left there, the way out
// was past an awake Slig to the mines of 1364,214, 85 deaths.
TEST(BotAoSaves, ARescueAWatcherKeepsHimFromIsTakenBackToBeforeItsGoal)
{
    const u32 never = ::Bot::FailFlag::kNeverLeavesItsScreen;
    EXPECT_TRUE(::Bot::Bot::StrandTakeBack(true, true, never, 2, 5, 0));
    EXPECT_TRUE(::Bot::Bot::StrandTakeBack(true, true, never, 2, 5, 1));
    // twice in a path at most
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(true, true, never, 2, 5, 2));
    // set out on from the same screen: nothing to take back
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(true, true, never, 2, 2, 0));
    // another failure, not a rescue or a kill, AE, or not saving them: as before
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(true, true, ::Bot::FailFlag::kOtherMudNearer, 2, 5, 0));
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(true, false, never, 2, 5, 0));
    EXPECT_FALSE(::Bot::Bot::StrandTakeBack(false, true, never, 2, 5, 0));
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

// AO, saving them: a death at the very frame and place of the last one at that action is no further try of it: the save gone back
// to was too late to change anything. The Rupture Farms return's path 15: #11005's rescue died at f=6586, then at 7393 and, from
// the save of 7386, at 7393 again: three, and the rescue was given up with the earlier save never tried. Not for ever: twice.
TEST(BotAoSaves, ADeathAtTheFrameAndPlaceOfTheLastIsNotAnotherTryOfTheAction)
{
    const std::array<s32, 3> last{7393, 5560, 793};
    EXPECT_TRUE(BotTestAccess::SameDeathAgain(true, last, 7393, 5560, 793, 0));
    EXPECT_TRUE(BotTestAccess::SameDeathAgain(true, last, 7393, 5560, 793, 1));
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(true, last, 7393, 5560, 793, 2));
    // (another frame or place is another try)
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(true, last, 7394, 5560, 793, 0));
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(true, last, 7393, 5535, 793, 0));
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(true, {6586, 5510, 793}, 7393, 5560, 793, 0));
    EXPECT_FALSE(BotTestAccess::SameDeathAgain(false, last, 7393, 5560, 793, 0));
}

// AO, saving them: a follower that steps off the end of its floor falls on at its walk and lands further out than Abe's own fall
// of that edge (AoFollowerLandX). The Stock Yards' path 2, #10007 off the ledge's end at 5510,315 came down at ~5578 onto
// Mine#8014 of 5585,674, where his own fall lands at 5560.
TEST(BotAoSaves, AFollowerSteppingOffItsFloorLandsFurtherOutTheFurtherItFalls)
{
    const auto landX = [](s32 belowY) -> s32
    {
        NavInput in;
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

// AO, saving them: a Mudokon on a ledge he has no near way up onto (AoFarOnto) is told from a cell of its screen off its ledge
// (RescueTask::AoFarTellCells), as one he has no way onto at all is. The Stock Yards' path 2: #9006, sent off the ledge of 315
// ahead of #10007, stands at 4636,675, and the way onto that floor from the 796 floor under it is back past the Slig of 800.
TEST(BotAoSaves, AMudokonOnAFloorWithOnlyAFarWayOntoItIsToldFromBelow)
{
    NavInput in;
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

// SY3: a Slig a spawner lets out chasing, on a floor with an end that falls onto the Mudokon's floor on its screen, counts among the Sligs
// of the rescue's way (ChaserDropsOnto); one whose floor has no way down there does not, nor one over a floor on another screen. The Stock
// Yards' path 3: the chasers walk the floor of 213 to its end at 440 and fall onto the floor of 314 by #7010.
TEST(BotAoSaves, Rescue_NotBegunWithAnAwakeSligAboutToDropOntoItsFloor)
{
    NavInput in;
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

// SY3: AO, a step onto another floor with an awake Slig on it (not taken over, on that floor's screen and height) costs more
// (Bot::AoSligFloorCost, EdgeCostFn); a step along his own floor, onto an empty one, or past a sleeping Slig does not. The Stock Yards' path
// 3: the leap from the landing's floor up the hoist of 440 to the floor of 213 under the Slig of 565 was the cheapest way on.
TEST(BotAoSaves, AStepOntoAFloorWithAnAwakeSligIsDear)
{
    NavInput in;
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

// The Scrabanian Temple's path 1, Secret Area A (R4): a Slig walked into the zone between two Slog kennels past a UXB on its way is
// planned with the UXB turned off first (the UXB's fact is a precondition of the walk), not left out for the hazard.
TEST(BotAoSaves, AKennelZoneWalkPastAUxbIsPlannedWithTheUxbTurnedOffFirst)
{
    NavInput in;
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

// The Scrabanian Temple's path 1, #8003 at 340,215 and #8007 at 390,214 on the ledge of 86..404 over the floor of 319: from the ledge the
// other is nearer from any cell that is not by the bird portal (doves), so the hello is told from the floor under it, where #8003 is
// the nearest (RecruitTask::AoHelloCellOff).
TEST(BotAoSaves, ATwoMudokonsOnALedgeAreToldHelloFromTheFloorUnderTheNearer)
{
    NavInput in;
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

// The Rupture Farms' path 18: #1007 (on the portal's floor, runs in by itself) and #10022 (has to be led) at portal 1002. The chant alone for
// #1007 first took the portal's opening and left #10022: the lead is the cheaper plan, #1007 runs in at its chant.
TEST(BotAoSaves, AChantAloneIsDearerWhereAMudokonThatMustBeLedWaitsAtTheSamePortal)
{
    NavInput in;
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

// Leading: a Slig of the background that shoots into the foreground, with no leg of the lead's way that passes it, is needed gone first
TEST(BotAoSaves, ALeadUnderABackgroundShooterNeedsItGone)
{
    NavInput in;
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

// AO: a walk over a screen's edge is not guarded by a Slig whose beat goes over it (one with a cell on the screen it starts from); one that
// stays on the far screen keeps the guard (the Stock Yards' path 2, 2663 to 3312; the Rupture Farms return's path 4)
TEST(BotAoSaves, AWalkOverAScreensEdgeIsNotGuardedByASligWhoseBeatGoesOverIt)
{
    NavInput in;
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
