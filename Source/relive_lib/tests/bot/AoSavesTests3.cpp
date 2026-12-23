#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Facts/Throws.hpp"
#include "../../Bot/Facts/BirdPortalFacts.hpp"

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

// AO, saving them: the doves gone again after a trip, with what scatters them (BirdPortal's IdlePortal_1: a Slig that shoots, a thing
// BirdPortal::ScaresDoves names near it) still there: no further trip, the cause is the reason. Gone with nothing to scatter them: a trip
// again. Seen back: as at the start.
TEST(BotAoSaves, TheDovesGoneAgainWithTheirCauseStillThereGetNoSecondTrip)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 949, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 100, 100);
    EXPECT_TRUE(bot.AskDovesOff(3661, "a Slig shoots on its screen"));
    bot.ForgetDovesOff(3661);
    EXPECT_FALSE(bot.AskDovesOff(3661, "a Slig shoots on its screen"));
    EXPECT_TRUE(bot.AskDovesOff(3661, ""));
    bot.ForgetDovesOff(3661);
    bot.DovesSeen(3661);
    EXPECT_TRUE(bot.AskDovesOff(3661, "a Slig stands 40 off it"));
    // the cause is the one noted when the doves went, while he was on the screen, and is dropped when they are seen back
    EXPECT_EQ(bot.DovesCause(3661), "");
    bot.NoteDovesGone(3661, "a Slig shoots on its screen");
    EXPECT_EQ(bot.DovesCause(3661), "a Slig shoots on its screen");
    bot.DovesSeen(3661);
    EXPECT_EQ(bot.DovesCause(3661), "");
}

// The game's own rule for what scatters an idle portal's doves is the bot's: a Slig within 75 across and 30 of its floor, at its scale.
TEST(BotAoSaves, ASligNearTheBirdPortalScattersItsDovesAsTheGameHasIt)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 949, 100, 0));
    NavFeature portal = Feature(FeatureKind::ePortal, 400, 40, 424, 100);
    in.mFeatures.push_back(portal);
    NavGraph g;
    g.Build(in);
    World world;
    SligAt slig;
    slig.mX = 450;
    slig.mY = 100;
    world.mSligs.push_back(slig);
    EXPECT_NE(BirdPortalFacts::ScattersNow(world, g, portal), "");
    world.mSligs[0].mX = 700;
    EXPECT_EQ(BirdPortalFacts::ScattersNow(world, g, portal), "");
    world.mSligs[0].mX = 450;
    world.mSligs[0].mHalf = true;
    EXPECT_EQ(BirdPortalFacts::ScattersNow(world, g, portal), "");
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
TEST(BotAoSaves, DISABLED_AWayTheFlyingMinesLeftNoTimeForIsTriedAgainWhenThereIsNoPlan)
{
    NavInput in;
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
    EXPECT_EQ(BotTestAccess::PathEntryLimit(true), 4);
    EXPECT_EQ(BotTestAccess::PathEntryLimit(false), 6);
}

// K1: a rescue whose way to its portal goes through a kennel's zone needs the kennel's switch first
TEST(BotAoSaves, ARescueNeedsTheSwitchesOfItsLeadWay)
{
    NavInput in;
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
TEST(BotAoSaves, DISABLED_ASligTakenOverForOneLeverPullsTheOneOnlyItGetsToAsWell)
{
    // (the domain: an AO Slig on a floor with two levers it can walk to, taken over from a ledge above)
    NavInput in;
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

// AO, saving them: a Slig alone in the background that shoots into the foreground is taken over from a cell in the
// foreground's cover and burst ("chant and explode that tiny Slig in the background", RuptureFarms' path 18, the Slig of
// 375..505,236 over the cover of 186..317). Not one that doesn't shoot into the foreground, and not from out of the cover.
TEST(BotAoSaves, DISABLED_ALoneBackgroundSligThatShootsIntoTheForegroundIsBurstFromACover)
{
    const auto cells = [](bool zShoot, bool ae)
    {
        NavInput in;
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
// RuptureFarms return's path 16: "Take over Slig#2001 and burst it" with #2001 alive and off his screen. Nobody to take over
// is not the take-over done: it fails till the game has that Slig dead (it was done every 150 frames to the frame cap, x5a).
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
    EXPECT_EQ(GameView::TrapDoorOpenFrames(), 20);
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
    EXPECT_TRUE(::Bot::Bot::AoTimedHopSlow(true, hop, top, down));
    // (not out of a timed run, not in AE, not a hop along a floor, not a fall)
    EXPECT_FALSE(::Bot::Bot::AoTimedHopSlow(false, hop, top, down));
    EXPECT_FALSE(::Bot::Bot::AoTimedHopSlow(true, hop, top, top));
    NavEdge fall;
    fall.mKind = EdgeKind::eFall;
    EXPECT_FALSE(::Bot::Bot::AoTimedHopSlow(true, fall, top, down));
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
    EXPECT_TRUE(BotTestAccess::RunInDeadEnd(true, 2015, runIn, noPlan));
    // (not in another path, not with none taken, not stuck for another reason, not in AE or out of save_all)
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(true, 2016, runIn, noPlan));
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(true, 2015, {-1, 0}, noPlan));
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(true, 2015, runIn, StuckWhy::eOther));
    EXPECT_FALSE(BotTestAccess::RunInDeadEnd(false, 2015, runIn, noPlan));
}

// AO, saving them: stuck with no plan down where a timed trap door let him in (RuptureFarms' path 15, the ledge of 694 under the
// door of ring #6000, the Slig below awake): that door is a dead end, not gone through again in this path
TEST(BotAoSaves, StuckWithNoPlanUnderATimedTrapDoorMakesItADeadEnd)
{
    EXPECT_EQ(BotTestAccess::TimedPullThing("Use #6000 and through at once"), "#6000");
    EXPECT_EQ(BotTestAccess::TimedPullThing("Use #6000"), "");
    const std::tuple<s32, std::string, s32> through{2015, "#6000", 694};
    const StuckWhy noPlan = StuckWhy::eNoPlan;
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(true, 2015, through, 694, noPlan));
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(true, 2015, through, 794, noPlan));
    // (not back up above where he came down, not in another path, not stuck for another reason, not in AE or out of save_all)
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(true, 2015, through, 316, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(true, 2016, through, 694, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(true, 2015, through, 694, StuckWhy::eOther));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(false, 2015, through, 694, noPlan));
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(true, 2015, {-1, std::string(), 0}, 694, noPlan));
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
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(true, 2015, through, 797, noPlan, leftAt, 19200));
    // (seen up above it: left then, and no later sighting moves it on)
    leftAt = BotTestAccess::TimedThroughLeftAt(2015, through, 312, 19624, leftAt);
    EXPECT_EQ(leftAt, 19624);
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2015, through, 213, 20557, leftAt), 19624);
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2015, through, 797, 32287, leftAt), 19624);
    EXPECT_FALSE(BotTestAccess::TimedThroughDeadEnd(true, 2015, through, 797, noPlan, leftAt, 32287));
    // (a rewind to before he left has him down there again: the dead end is the door's until that frame comes round)
    EXPECT_TRUE(BotTestAccess::TimedThroughDeadEnd(true, 2015, through, 794, noPlan, leftAt, 18021));
    // (and leaving earlier on the new try is taken from then)
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2015, through, 312, 18900, leftAt), 18900);
    // (another path's door, or none, is not left by being high up here)
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2016, through, 312, 19624, -1), -1);
    EXPECT_EQ(BotTestAccess::TimedThroughLeftAt(2015, {-1, std::string(), 0}, 312, 19624, -1), -1);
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

// A follower's way walks on from its floor onto the next at the same height before it drops off onto the next screen: that drop is
// its screen drop all the same (AoScreenDropEdge). The Rupture Farms return's path 16, #6002 from 5435,313 over onto the floor of
// 6304..6622 and off its end into the hole down to 693.
TEST(BotAoSaves, AFollowerWalkedOntoTheNextFloorIsCalledOffItsEnd)
{
    NavInput in;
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
TEST(BotAoSaves, DISABLED_ABirdPortalUnderAClawIsChantedOpenBeforeTheGrenades)
{
    NavInput in;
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

TEST(BotAoSaves, DeathsOnTheOnlyFallTheOnesHeLeadsHaveDoNotRuleItOut)
{
    // (the Rupture Farms return's path 4: the fall 2588,675->2538,774, with a hop and a hoist down beside it that are his only)
    EXPECT_FALSE(LedgeFallHasAnotherWayForThem(800));
    EXPECT_TRUE(LedgeFallHasAnotherWayForThem(400));
    using A = BotTestAccess;
    // AO, saving them, one following him, their fall with no other way of theirs: kept, though he has another way
    EXPECT_FALSE(A::DeathsMayBanBy(true, true, true, true, false));
    // with another way of theirs, ruled out as before
    EXPECT_TRUE(A::DeathsMayBanBy(true, true, true, true, true));
    // no one following, not saving them, AE, or a way that is his only (a hop): his own other way is enough, as before
    EXPECT_TRUE(A::DeathsMayBanBy(true, false, true, true, false));
    EXPECT_TRUE(A::DeathsMayBanBy(false, true, true, true, false));
    EXPECT_TRUE(A::DeathsMayBanBy(true, true, false, true, false));
    // and never with no other way for him
    EXPECT_FALSE(A::DeathsMayBanBy(false, false, false, false, false));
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

// RFR8: the hello cell where the other Mudokon isn't the nearest is one he can get to from where he is, and a rescue that fails for
// another Mudokon nearer to him wherever he can talk from doesn't count toward giving it up for good (until that one is rescued)
TEST(BotAoSaves, TheHelloCellPastTheOtherMudokonIsOneHeCanGetTo)
{
    NavInput in;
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
    EXPECT_FALSE(::Bot::Bot::CountsTowardGivingUp(true, ::Bot::FailFlag::kOtherMudNearer));
    EXPECT_TRUE(::Bot::Bot::CountsTowardGivingUp(true, 0));
    EXPECT_TRUE(::Bot::Bot::CountsTowardGivingUp(true, ::Bot::FailFlag::kLiftAway));
}

// AO save_all: a Slig past a wall down to the Mudokon's floor can't come at Abe there nor see him: no Slig to hide from on the
// way to the Mudokon. The Rupture Farms return's path 15: the Slig at 4393,315 past the wall of 5449, #4005 at 5686,317; he
// went off the floor and back twelve times and gave the rescue up.
TEST(BotAoSaves, ASligPastAWallIsNoSligToHideFromOnTheMudokonsFloor)
{
    NavInput in;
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
            world.mGotRidOf.insert(2001);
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
            world.mGotRidOf.insert(6005);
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
