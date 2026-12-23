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

static Entity MineCarAt2287()
{
    return MakeEntity(EntityKind::eMineCar, 2000, 2262, 680, 2312, 720);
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

static RimTakeOver RimTakeOverOf(s32 lowerBeatMax)
{
    NavInput in;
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

// SY3: a bird portal's crossing with an awake Slig on the landing's screen is done where it lets him out (any cell within three of the
// landing, whatever the next step is, a walk or none): the walk back to the landing cell is time in the open. Not where none is awake.
// The Stock Yards' path 3: out at 340,313 for the cell 290, the chasers dropped onto his floor at 365 meanwhile.
TEST(BotGoTo, DISABLED_PortalLandingGoal_DoneWhereHeLandsWithAnAwakeSligOnTheScreen)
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

// SY3: one noise per listen: a Slig of his level and screen that listens to a noise of his (SligAt::mListening) holds back a hop, a running
// jump or a roll (GoToTask::ListeningSligOnLevel); not one that is not listening, one asleep or taken over, on another level or another
// screen. The Stock Yards' path 3, the mine field: a hop landed in the 120 frames the Slig of the bombs listens after the roll out was
// shot the frame after, in the invisible zone.
TEST(BotGoTo, Noise_NoSecondNoisyMoveWhileALevelSligListens)
{
    NavInput in;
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

// AO save_all: a Slig he would have to wait for under a hoist is in the way of the crossing as one he has fled from is: the beat way is wanted
// then (BeatWayTask::Wanted) over a floor of several screens that the Slig's beat spans. Without the note, and with no flight: not.
TEST(BotBeatWay, ASligWaitedForUnderAHoistIsInTheWayAsOneFledFromIs)
{
    const auto wanted = [](bool noted, bool fled)
    {
        ::Bot::Bot bot;
        NavInput in;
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

// AE, saving them: a wired follower is not taken onto the screen of a sleeping Slig (a run is a noise that wakes it within 6 cells), but over a screen
// with none, with it not wired, or in AO.
TEST(BotGoTo, DISABLED_Rescue_NoWiredFollowerPastASleeper)
{
    NavInput in;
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

TEST(BotGoTo, DISABLED_Rescue_NoWiredFollowerPastASleeperOfTheMapNotSeenYet)
{
    NavInput in;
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

// AE, saving them: the leave from a cover is timed for what follows the leap too where it lands him in the open: the turn and the walk
// on to the next cover. FeeCo's path 4, the hoist down from the cover of 1212,620 to the open floor of 720 and on to the cover of 1262:
// timed for 50 frames, 76 taken, shot dead on arriving at 1262 (Abe died there 7 times).
TEST(BotGoTo, DISABLED_TheLeaveFromACoverCountsTheWalkOnFromWhereItLandsInTheOpen)
{
    NavInput in;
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

// The car comes to the first screen of the Mudokons' with both Sligs of 2550..2775 alive: it is not stopped for a way out (no Action press);
// it is parked in it while the alarm sounds, then the pass is made to the cell short of the second beam (2825): let go of at 2725
TEST(BotRideCar, DISABLED_Ride_NotDoneWhileASligOfItsTrackLives)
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
TEST(BotRideCar, DISABLED_Ride_StopsLastCellShortOfWhatItMustNotTouch)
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

// Section 16 (2): a leg begun in a window that is certain for as long as it lasts is not broken off by the flee reflex
TEST(BotFlee, DISABLED_NotBrokenOffInACertainWindow)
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

// A crossing from the screen of 1264 onto the edge cell 615 of the next: he sets off on 1264's screen, so the cell over the edge is where he
// stands before it, not an end of it. The Scrabanian Temple's path 1: at 615 the walk on to 590 and the walk back to 1264 were as near, and he
// went back over and over ("turned back 6 times between 615,319 and 1314,319").
TEST(BotGoTo, ACrossingOntoAScreensEdgeCellEndsThereNotBackAcrossTheEdgeHeCameFrom)
{
    NavInput in;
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

// AO: hurried (a Scrab after him), the way to his open bird portal is one move: the running jump from where he is, a few cells short of it,
// not a walk to a cell, a stop and a hop. Not unhurried, not in AE. The Scrabanian Temple's path 6, down onto the floor of 797 with the portal
// of 365 75 px on and the Scrab turning at 515.
TEST(BotGoTo, DISABLED_HurriedTheOpenPortalIsRunIntoAtAJumpFromWhereHeIs)
{
    const auto first = [](bool ae, bool hurry)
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

// AO: down off a ledge by a hop (not a hoist) onto a floor a Scrab is on, with the way going on along it: the run is held through the landing too.
// Stock Yards 6's ledge of 1389,1177, hopped down to 1489,1276 with the Scrab at 1514 (sy6h/k2.trace: stood 13 frames in m98 and the Scrab had him).
TEST(BotGoTo, ADropByAHopOntoAScrabsFloorIsLetGoOfIntoARun)
{
    NavInput in;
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

// AO: down a hoist onto a Scrab's floor with the bird portal a few cells along it the way goes into: the run is held through the landing toward the
// portal as it is toward a cell on (the portal's edge starts at the landing's own cell, its middle further on). The Scrabanian Temple's path 6.
TEST(BotGoTo, ADropOntoAScrabsFloorIsLetGoOfIntoARunTowardAPortalOnIt)
{
    NavInput in;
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

// AO: the climb up the hoists is timed with the way he faces on the ledge: the mine's box is met on the side he hangs on, so one mine track clears for one
// facing and not the other. The Scrabanian Temple's path 6, the chain of 3562,1174 up to 3562,795.
TEST(BotGoTo, TheClimbsTimingFollowsTheWayHeFacesOnTheLedge)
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

// SY1: stood on a Slig's floor by a gap, the Slig about to see him, a hop over the gap that catches the far ledge is a way out of its
// line if it does not see him before he hangs there (BeatWayTask::HangOffEdge). The Stock Yards' path 1, Secret B: at 4536,1278 on
// the beat of the Slig of the floor of 1276, shot as it came back, every try: "hang from the pit's edges while the Sligs pass".
TEST(BotBeatWay, DISABLED_AHopThatCatchesTheFarLedgeHidesHimFromASligComingBack)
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

TEST(BotBeats, DISABLED_AHangsRimIsATakeOverStandWhenTheLevelSligsBeatLeavesTheScreen)
{
    const RimTakeOver far = RimTakeOverOf(5600);
    ASSERT_TRUE(far.mFound);
    EXPECT_TRUE(far.mWindow);
    EXPECT_FALSE(far.mWantsLowerDead);
    // (the Sligs' beats as the Stock Yards' path 1 has them promise no overlap: no window stand, the other Slig dead first)
    // (the lower Slig's beat inside the screen: always in sight of the rim, dead first, no window)
    const RimTakeOver near = RimTakeOverOf(4700);
    if (near.mFound)
    {
        EXPECT_FALSE(near.mWindow);
        EXPECT_TRUE(near.mWantsLowerDead);
    }
    // (AE: none of it)
    const RimTakeOver ae = RimTakeOverOf(5600);
    EXPECT_FALSE(ae.mWindow);
}

// (before a walk the old goal: only the landing cell, as PortalLandingGoal only ends a crossing early before a jump; it moved Paramonian
// Temple 2's done cell 46 frames sooner)
TEST(BotGoTo, DISABLED_PortalLandingGoalUnchangedBeforeAWalk)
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

TEST(BotBeats, ABeatWayEndsWhereAPortalLetsHimOutWhenTheNextCrossingStartsThere)
{
    ::Bot::BeatWayTask way("w", 3);
    EXPECT_FALSE(way.IsDoneAt(4));
    EXPECT_TRUE(way.IsDoneAt(3));
    way.AlsoDoneWhere([](s32 n) { return n == 4; });
    EXPECT_TRUE(way.IsDoneAt(4));
    EXPECT_FALSE(way.IsDoneAt(5));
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

// AO save_all: the wait under a hoist (ClimbSortieWaits) is for a sortie. A flight (the reflex off the floor of a Slig that woke next to him, a hurried GoTo)
// goes up at once: the Slig there has seen him already, waiting is what kills. RuptureFarms' path 15, off the floor of the Slig at 1582,1173 by the hoist of 1389.
TEST(BotGoTo, AHurriedClimbUnderAHoistIsNotWaitedForTheSligsBacks)
{
    ::Bot::Bot bot;
    NavInput in;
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
