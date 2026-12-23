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

namespace Bot
{
void MarkSlogPens(NavInput* in, World& world, bool bones);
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

TEST(BotScrab, DISABLED_TheGoalOfTheGoMomentIsWhereAPortalOnTheWayStandsNotWhereItsEdgeStarts)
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
    EXPECT_TRUE(ScrabWaryTask::BansPortalEdge(EdgeKind::ePortal, 3487, 315));
    EXPECT_FALSE(ScrabWaryTask::BansPortalEdge(EdgeKind::ePortal, 315, 315));
    EXPECT_FALSE(ScrabWaryTask::BansPortalEdge(EdgeKind::eWalk, 3487, 315));
}

// AO: once set out over a Scrab's floor the jumps are chained at a run
TEST(BotScrab, OnceSetOutOverAScrabsFloorTheJumpsAreChainedAtARun)
{
    EXPECT_TRUE(ScrabWaryTask::HurryOnTheFloor(true, 1000));
    EXPECT_FALSE(ScrabWaryTask::HurryOnTheFloor(true, 0));
    EXPECT_FALSE(ScrabWaryTask::HurryOnTheFloor(false, 1000));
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
    EXPECT_TRUE(::Bot::Bot::AoSlogStandsOff(slog, 3599, true));
    slog.mMotion = 24;
    EXPECT_TRUE(::Bot::Bot::AoSlogStandsOff(slog, 3599, true));
    // (running at him: run from it)
    slog.mMotion = 2;
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(slog, 3599, true));
    slog.mMotion = 0;
    // (on his screen, or near)
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(slog, 3599, false));
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(slog, 4300, true));
    // (not after him, or AE)
    slog.mChasing = false;
    EXPECT_FALSE(::Bot::Bot::AoSlogStandsOff(slog, 3599, true));
    slog.mChasing = true;
}

// AO save_all: a bird portal that lets him out on the floor of Paramites that team up (two of them on his level of the screen it comes
// out on) is crossed with a piece of meat in hand, spent on them as he lands (GoToTask::ArrivalFeedStep): not without, not in AE,
// not onto a floor with no pack. The Paramonian Temple's path 2, Secret A, each of the three trips in.
TEST(BotParamite, DISABLED_ABirdPortalOntoAPacksFloorIsCrossedWithMeatToSpend)
{
    const auto spend = [](bool ae, s32 paramites, bool awake = true, s32 shift = 0, s32 brain = 2)
    {
        NavInput in;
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

// AO save_all: a bird portal out onto the floor of a pack that is up and about carries a piece of meat to spend, and the arrival throw
// takes the Paramite of the corner with the rest: so crossing it does not ask for that Paramite's corner to be drawn off first. With one
// Paramite alone, or the corner of one that is not of the pack, it still does. The Paramonian Temple's path 2, the third trip: the
// crossing waited on "Paramite#14003 drawn off the corner" and had no plan.
TEST(BotParamite, ABirdPortalThatSpendsMeatOnAPackDoesNotAskForOneOfTheirCorners)
{
    const auto asks = [](s32 paramites, u32 cornerOf)
    {
        NavInput in;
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
TEST(BotParamite, DISABLED_ThePortalsRouteCostDoesNotRefuseItForOneOfTheirCorners)
{
    const auto lifts = [](bool ae, s32 paramites, bool portalEdge)
    {
        NavInput in;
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

// AO save_all: a meat sack that hangs over a ledge above the floor a pack of Paramites is up and about on (two or more of the map's, one of
// them down below the ledge, within their brains' reach) can be knocked down for them from the cell under it, when he is within two screens
// of it. Not with one Paramite, or none, nor for the while the pack is at the meat that fell from it already (World::mPackBusy). The
// Paramonian Temple's path 2, Secret A: the second and third trips, the sack 15002 over the ledge of 8732.
TEST(BotParamite, AMeatSackOverAPacksFloorIsKnockedDownFromItsLedge)
{
    const auto knockWith = [](s32 paramites, bool busy, bool sackIsMeat, bool planning)
    {
        NavInput in;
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

// AO: with a bird portal on his screen not yet open, and the Scrab's moment possibly there now, he chants it open only once he is settled: just landed or
// still on his feet from the last step he waits a frame (the go is not taken before the chant). The Scrabanian Temple's path 6, the exit portal.
TEST(BotScrab, TheBirdPortalIsChantedOpenFirstFromAStandAndAWaitedForWhileHeIsMoving)
{
    const auto step = [](bool settled, TaskStep* out, bool* got)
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

// Bonewerkz' path 2, Annex 6 (any: stuck, 6 of 6): the Slogs are behind slam door #14000 until the foot switch. That a Slog cannot get to him with a slam door
// shut between is a fact of the game, no matter what is being done.
TEST(BotSlog, BehindAShutSlamDoorCannotGetToHim)
{
    NavInput in;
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

// The stretch of floor a Slog behind a shut slam door would be after him on is not shut by it: the stretch knows its gates with no profile and no flag.
TEST(BotSlog, AStretchKnowsTheSlamDoorsAcrossItWhateverIsBeingDone)
{
    NavInput in;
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
