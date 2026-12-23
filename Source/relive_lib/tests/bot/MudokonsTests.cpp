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
    in.mSaves = true;
    in.mLines.push_back(Line(1300, 798, 1650, 798, 0));
    NavFeature wall13 = Feature(FeatureKind::eBarrier, 1568, 727, 1576, 797);
    wall13.mSwitch = 13;
    wall13.mStartClosed = true;
    wall13.mBeam = true;
    in.mFeatures.push_back(wall13);
    return in;
}

// A room of one floor, 3350..3676 at 1276 (cells 3362..3662), Mudokon#9 at 3462 by a mine whose middle is at mineX
static Domain AoSmallBlastRoom(NavGraph& g, World& world, s32 left, s32 mineX)
{
    NavInput in;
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

// ---- SY1 stage 2: "hello" to a Slig off its floor's end ----

// A floor that ends at 2425 with a Slig beat of 2100..2399, a floor over it, and (when with) a platform past the pit
static std::string GreetOffPlan(bool drop, bool levelCell, bool* built, bool landing = false, bool topSlig = false, std::string* names = nullptr, bool hang = true, bool* hangFact = nullptr)
{
    NavInput in;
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

// SY1: the "hello" off a floor's end, and the climb to its cell, are begun only with frames enough before a Slig level with the cell
// is on its screen (BeatWayTask::AwayFrames, GreetOffTask::Room): at the Stock Yards' f=1414 the word was said as Slig#8006 was due on the
// top floor's screen 38 frames on, and it shot him there, and the Mudokons between them, as he went down.
static NavGraph GreetFloors()
{
    NavInput in;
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

// A pair take-over (the other Slig shoots the one taken over) is also built with the other Slig dead first where an action kills it: the
// "hello" off its floor's end, then the one taken over alone from the cells the other kept him out of
static std::string PairWithAGreet(bool drop, bool* greeted, std::string* names, bool deadOther = false)
{
    NavInput in;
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

static NavInput ErrandHoist()
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2000, 600, 2900, 600, 0));
    in.mLines.push_back(Line(2000, 800, 2900, 800, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 2400, 600, 2424, 795));
    return in;
}

// AO: a meat saw over a follower's walk that never rests between its strokes as its switch is, and rests 45 frames the other
// way: the one to turn with its lever first (RuptureFarms' path 15, Secret Area B: saw 11002 over the floor of 794, sw39)
TEST(BotRescue, AMeatSawThatNeverRestsOverAFollowersWayIsOneToTurnTheOtherWay)
{
    SweepAt saw;
    saw.mX1 = 5493;
    saw.mX2 = 5517;
    saw.mY1 = 703;
    saw.mY2 = 726;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 65 * 256;
    saw.mSpeed = 6 * 256;
    saw.mRest = 0;
    saw.mNextRest = 0;
    saw.mByMiddle = true;
    saw.mFlipSwitch = 39;
    saw.mFlipValue = 1;
    saw.mFlipRest = 45;
    std::vector<SweepAt> sweeps{saw};
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5460, 5560, 794, false), &sweeps[0]);
    // (not off its way, nor one that rests as it is, nor one with no rest the other way either, nor one no switch turns)
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5300, 5460, 794, false), nullptr);
    sweeps[0].mNextRest = 45;
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5460, 5560, 794, false), nullptr);
    sweeps[0].mNextRest = 0;
    sweeps[0].mFlipRest = 0;
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5460, 5560, 794, false), nullptr);
    sweeps[0].mFlipRest = 45;
    sweeps[0].mFlipSwitch = -1;
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5460, 5560, 794, false), nullptr);
}

// AO: and once that lever is pulled, the saw on the floor below that rested is the one that never rests: on the lead to the
// portal it is turned back (RuptureFarms' path 15, Secret Area B: the saw of 5574..5598 over the floor of 1275, the Mudokon
// landed right of it at 5660 and the portal at 5435, "flip the lever again")
TEST(BotRescue, AMeatSawThatNeverRestsOverTheLeadToThePortalIsTurnedBack)
{
    SweepAt saw;
    saw.mX1 = 5569;
    saw.mX2 = 5593;
    saw.mY1 = 1204;
    saw.mY2 = 1227;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 47 * 256;
    saw.mOffset = 47 * 256;
    saw.mSpeed = 6 * 256;
    saw.mRest = 0;
    saw.mNextRest = 0;
    saw.mByMiddle = true;
    saw.mFlipSwitch = 39;
    saw.mFlipValue = 0;
    saw.mFlipRest = 45;
    std::vector<SweepAt> sweeps{saw};
    // the lead runs right to left: from where it lands to the portal
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5660, 5435, 1275, false), &sweeps[0]);
    // past it already, or on the floor above it, none
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5540, 5435, 1275, false), nullptr);
    EXPECT_EQ(RescueTask::GaplessSaw(sweeps, 5660, 5435, 1172, false), nullptr);
}

// AO, saving them: the cell to talk to a Mudokon from is not one within reach of a bird portal's doves, by the map's portal, whether
// its doves are back yet or not (Rupture Farms' path 15, Secret D: #14000 at 8632 told from 8682, 65 off the left edge of the portal
// of 8747,1279, each time he came back onto its screen for the doves). AE's go by the portals waiting for the chant, as before.
TEST(BotRecruit, DISABLED_AnAoTalkCellWithinReachOfABirdPortalsDovesScaresThem)
{
    NavInput ao;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 14006, 8747, 1255, 8771, 1279));
    NavNode node;
    node.mX = 8682;
    node.mY = 1274;
    EXPECT_TRUE(RecruitTask::TalkScaresDoves(ao, world, node));
    node.mX = 8582;
    EXPECT_FALSE(RecruitTask::TalkScaresDoves(ao, world, node));
    node.mX = 8682;
    node.mY = 1174;
    EXPECT_FALSE(RecruitTask::TalkScaresDoves(ao, world, node));
    NavInput ae;
    node.mY = 1274;
    EXPECT_FALSE(RecruitTask::TalkScaresDoves(ae, world, node));
}

// The cell to talk to a Mudokon from is not next to a mine, unless that mine is blown up: the graph keeps its cell a hazard
// (Rupture Farms' path 15, Secret D: Mine#14002 of 8607 blown up, the cells by #14000 at 8632 were all refused but the one in
// reach of the portal's doves)
TEST(BotRecruit, DISABLED_ATalkCellBesideABlownUpMineIsNoLongerRefused)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHazard, 151, 80, 174, 104));
    NavGraph g;
    g.Build(in);
    const s32 mine = g.NodeAt(162, 100, false);
    ASSERT_GE(mine, 0);
    const s32 by = g.NodeAt(g.StepX(g.Nodes()[mine].mX, 1, false), 100, false);
    ASSERT_GE(by, 0);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMine, 14002, 151, 80, 174, 100));
    EXPECT_TRUE(RecruitTask::BesideLiveHazard(g, world, g.Nodes()[by]));
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(RecruitTask::BesideLiveHazard(g, world, g.Nodes()[by]));
    // (a hazard that is no mine, as before)
    World none;
    EXPECT_TRUE(RecruitTask::BesideLiveHazard(g, none, g.Nodes()[by]));
}

TEST(BotBlind, AWalkUnderZulag7sDrillIsTimedForWhenTheMudokonGetsThere)
{
    // Going up from 710: clear of its head from 51 frames on until 88, the walk through by then
    EXPECT_TRUE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(710, 1), 887, 720, 962));
    // From 700: back down to its head as it may still be under it
    EXPECT_FALSE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(700, 1), 887, 720, 962));
    // At the top, on its way down; and at the bottom
    EXPECT_FALSE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(641, 2), 887, 720, 962));
    EXPECT_FALSE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(722, 1), 887, 720, 962));
    // Far from it: no matter
    SweepAt away = Zulag7Drill(641, 2);
    away.mX1 += 400;
    away.mX2 += 400;
    EXPECT_TRUE(RescueTask::BlindWalkClearOfSweep(away, 887, 720, 962));
    // The other way, from 962 back to 887: under it later (36 to go, not 7), so told with it lower
    EXPECT_FALSE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(710, 1), 962, 720, 887));
    EXPECT_TRUE(RescueTask::BlindWalkClearOfSweep(Zulag7Drill(716, 1), 962, 720, 887));
}

// AE, saving them, the Brewery's Zulag 7: a blind Mudokon whose lead down to the Slogs' floors failed twice is taken out of
// the escort of the others, which is had without it (p6/r10: all three given up)
TEST(BotBlind, ABlindMudokonsLeadFailedTwiceIsNoPartOfTheEscort)
{
    Domain d;
    const auto step = [&d](StepKind kind, u32 entity, std::vector<u32> group)
    {
        DomainStep s;
        s.mKind = kind;
        s.mEntity = entity;
        s.mGroup = std::move(group);
        d.mSteps.push_back(s);
        return static_cast<s32>(d.mSteps.size()) - 1;
    };
    Goap::Action lead11000;
    lead11000.mName = "Lead Mudokon#11000 to the lift at 1337,460 down to the Slogs' floors";
    lead11000.mTag = step(StepKind::eLeadOff, 11000, {});
    lead11000.mEffects = {{Key::LedDown(11000), 1}};
    Goap::Action lead1000;
    lead1000.mName = "Lead Mudokon#1000 to the lift at 1337,460 down to the Slogs' floors";
    lead1000.mTag = step(StepKind::eLeadOff, 1000, {});
    Goap::Action escort;
    escort.mName = "Lead the blind Mudokons #1000 #11000 from the lift at 1337,460 down over the Slogs' floors to BirdPortal#10001";
    escort.mTag = step(StepKind::eBlindEscort, 10001, {1000, 11000});
    escort.mPre = {{Key::LedDown(1000), 1}, {Key::Mud(1000), 0}, {Key::LedDown(11000), 1}, {Key::Mud(11000), 0}};
    escort.mEffects = {{Key::Mud(1000), 1}, {Key::Mud(11000), 1}};
    d.mActions = {lead11000, lead1000, escort};

    // Once: as it was
    std::map<std::string, s32> failed{{lead11000.mName, 1}};
    Domain::DropFailedFromEscorts(d, failed);
    EXPECT_EQ(d.mSteps[escort.mTag].mGroup.size(), 2u);
    EXPECT_EQ(d.mActions[2].mPre.size(), 4u);

    failed[lead11000.mName] = 2;
    Domain::DropFailedFromEscorts(d, failed);
    ASSERT_EQ(d.mActions.size(), 3u);
    EXPECT_EQ(d.mSteps[escort.mTag].mGroup, std::vector<u32>{1000});
    const std::vector<Goap::Fact> pre{{Key::LedDown(1000), 1}, {Key::Mud(1000), 0}};
    const std::vector<Goap::Fact> gives{{Key::Mud(1000), 1}};
    EXPECT_EQ(d.mActions[2].mPre, pre);
    EXPECT_EQ(d.mActions[2].mEffects, gives);

    // All of its group gone: no escort
    failed[lead1000.mName] = 2;
    Domain::DropFailedFromEscorts(d, failed);
    EXPECT_EQ(d.mActions.size(), 2u);
}

TEST(BotAoTalk, AHelloIsBlockedByAnAlertedMudokon)
{
    World world;
    world.mEntities.push_back(AoTalkMud(6013, 7483));
    world.mEntities.push_back(AoTalkMud(6014, 7558));
    world.mEntities[1].mAlerted = true;
    bool alerted = false;
    // 7433 is the nearest to 6013, and it is blocked all the same
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7433, 314, 6013, &alerted), 6014u);
    EXPECT_TRUE(alerted);
    world.mEntities[1].mAlerted = false;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7433, 314, 6013, &alerted), 0u);
    EXPECT_FALSE(alerted);
}

TEST(BotAoTalk, AHelloGoesToTheNearestMudokonOnly)
{
    World world;
    world.mEntities.push_back(AoTalkMud(6013, 7483));
    world.mEntities.push_back(AoTalkMud(6014, 7558));
    bool alerted = true;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7533, 314, 6013, &alerted), 6014u);
    EXPECT_FALSE(alerted);
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7433, 314, 6013), 0u);
    // As near: both pass the game's test, and the first updated answers: blocked
    World tie;
    tie.mEntities.push_back(AoTalkMud(6013, 7483));
    tie.mEntities.push_back(AoTalkMud(6014, 7559));
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(tie, 7521, 314, 6013), 6014u);
    // The nearer one dead or gone
    world.mEntities[1].mLive = false;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7533, 314, 6013), 0u);
    world.mEntities[1].mLive = true;
    world.mEntities[1].mGone = true;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7533, 314, 6013), 0u);
    world.mEntities[1].mGone = false;
    // A ring or lift Mudokon at 25
    World::ListenerAt l;
    l.mX = 7508;
    l.mY = 314;
    world.mEntities.pop_back();
    world.mListeners.push_back(l);
    EXPECT_EQ(::Bot::RecruitTask::AoHelloBlocker(world, 7533, 314, 6013), ::Bot::RecruitTask::kAoListener);
}

TEST(BotAoTalk, AoDistanceIsTheGamesMathDistance)
{
    EXPECT_EQ(::Bot::RecruitTask::AoDistance(0, 0, 50, 0), 50);
    EXPECT_EQ(::Bot::RecruitTask::AoDistance(0, 0, 50, 20), 60);
    EXPECT_EQ(::Bot::RecruitTask::AoDistance(0, 0, 20, 50), 60);
    EXPECT_EQ(::Bot::RecruitTask::AoDistance(0, 0, 30, 30), 45);
}

TEST(BotKillAll, ABlindMudokonIsKilledWhereItStandsBeforeAnyChantForIt)
{
    ASSERT_TRUE(::Bot::RescueTask::KillBeforeChant(true, 0, true, true, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(false, 0, true, true, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(true, 2, true, true, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(true, 0, false, true, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(true, 0, true, false, false));
    ASSERT_FALSE(::Bot::RescueTask::KillBeforeChant(true, 0, true, true, true));
}

TEST(BotKillAll, AKillWaitsWhileASadHandStillWantedOnItsScreenWouldHearTheDeath)
{
    ASSERT_TRUE(::Bot::Bot::KillWaitsForHand(true, false, true, true, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(false, false, true, true, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, true, true, true, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, false, false, true, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, false, true, false, 15, 15));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, false, true, true, 15, 14));
    ASSERT_FALSE(::Bot::Bot::KillWaitsForHand(true, false, true, true, -1, -1));
}

TEST(BotKillAll, AHandOfTheWheelsIsWantedAsItIsUntilTheirSwitchIsOn)
{
    const u32 here = Key::kRegion;
    std::vector<Goap::Action> actions;
    actions.push_back({"Work together", {{here, 1}, {Key::Mud(1), 0}, {Key::Mud(2), 0}}, {{Key::Switch(165), 1}}, 100});
    for (u32 id = 1; id <= 3; id++)
    {
        actions.push_back({"Kill " + std::to_string(id), {{here, 1}, {Key::Mud(id), 0}}, {{Key::Mud(id), 2}}, 50});
    }
    Goap::State start;
    start.Set(here, 1);
    EXPECT_TRUE(Domain::WantedAsItIs(start, {Key::Mud(1), 2}, actions, true));
    EXPECT_TRUE(Domain::WantedAsItIs(start, {Key::Mud(2), 2}, actions, true));
    EXPECT_FALSE(Domain::WantedAsItIs(start, {Key::Mud(3), 2}, actions, true));
    start.Set(Key::Switch(165), 1);
    actions.erase(actions.begin());
    for (u32 id = 1; id <= 3; id++)
    {
        EXPECT_FALSE(Domain::WantedAsItIs(start, {Key::Mud(id), 2}, actions, true));
    }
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

TEST(BotBlindLead, ADropRefusedForTheSlogIsAskedAgainNotFailed)
{
    EXPECT_TRUE(::Bot::BlindEscortTask::DropIsRetried(0));
    EXPECT_TRUE(::Bot::BlindEscortTask::DropIsRetried(39));
    EXPECT_FALSE(::Bot::BlindEscortTask::DropIsRetried(40));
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

TEST(BotRescue, HeWaitsForAFollowersSawOutOfTheWayOfSawsHimself)
{
    NavInput in;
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
    EXPECT_TRUE(RescueTask::SackMealWaits(0, 0, 0, true));
    EXPECT_FALSE(RescueTask::SackMealWaits(0, 0, 0, false));
    EXPECT_FALSE(RescueTask::SackMealWaits(1, 0, 0, true));
    EXPECT_FALSE(RescueTask::SackMealWaits(0, 1, 0, true));
    EXPECT_FALSE(RescueTask::SackMealWaits(0, 0, 500, true));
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

// AE: the bad ending (BDENDING) takes Abe away in the final Zulag just as the good one does: the run is over for every profile, not only
// those that save Mudokons (an `any` run waited there and reported stuck with 1429 deaths).
TEST(BotEnding, AbeGoneInTheFinalZulagEndsTheRunForEveryProfile)
{
    EXPECT_FALSE(::Bot::Bot::GameEndedWithAbeGone(::Bot::Ending::eAny, true, true, false, false));
}

// AE, the Mines' path 5: a blind Mudokon sent back to its chiselling (brain 1) by a Slig's word is not following, whatever the game's follow flag
// says (World::FollowsAbe): it is told again, not waited for.
TEST(BotMudokons, ABlindWorkerBackAtItsChisellingIsNotFollowing)
{
    EXPECT_TRUE(::Bot::World::FollowsAbe(true, 4));
    EXPECT_FALSE(::Bot::World::FollowsAbe(true, 1));
    EXPECT_FALSE(::Bot::World::FollowsAbe(false, 4));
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

// AE, saving them: a Mudokon dies under a rescue of another (or in the same blast as Abe): that is not a death of the rescue, its count stays.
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

// Plan 1b L2: a leg ends only where his whole box is in one cover. The run carries 100 px: from 437 it lands on 537, whose box 524..550 is
// 2 px out of the cover that ends at 548 (the old stop of 75 px landed there too); from 412 it lands on 512, a stop
TEST(BotLead, ALegEndsOnlyWhereHisWholeBoxIsInOneCover)
{
    NavInput in;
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

// Section 17: no count of frames opens the gate of a word said from a ledge to a Mudokon on the Sligs' floor: with a Slig always facing him
// the errand fails with its cause (kNoWindow) and never speaks. Today the wait ran out after 6,000 frames and the word was said.
TEST(BotRescue, DISABLED_ARemoteWordIsNeverSaidBecauseTheWaitRanOut)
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

// The Scrabanian Temple's path 1: a follower on the floor of its own worker portal (it runs in by itself when that opens) is not called down
// off the end of its floor as he leads; one on a floor with no portal of its own is (GoToTask's call-down).
TEST(BotRescue, AFollowerIsNotCalledDownOffItsPortalsFloorAsHeLeads)
{
    const auto logs = [](bool portal)
    {
        ::Bot::Bot bot;
        NavInput in;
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
    EXPECT_TRUE(::Bot::ClearSligTask::ChantWhileOff());
}

TEST(BotAoGreet, TheChantIsHeldWhileTheSligToTakeOverIsOffTheScreenForAnAoSaveAll)
{
    NavInput in;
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

// AO, saving them: a hello is planned only from hung under its cell: the hoist up that ends in the cell gives the fact the hello needs
TEST(BotAoGreet, AGreetingNeedsTheHangTheHoistUpToItsCellGives)
{
    bool built = false;
    bool fact = false;
    const std::string text = GreetOffPlan(true, false, &built, false, false, nullptr, true, &fact);
    EXPECT_TRUE(built) << text;
    EXPECT_TRUE(fact) << text;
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
