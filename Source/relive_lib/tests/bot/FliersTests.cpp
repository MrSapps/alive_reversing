#include "../BotTestsShared.hpp"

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

TEST(BotFlierSight, AFloorCeilingOrWallBetweenTwoPointsBlocksTheSightOfAFlyingSlig)
{
    // A wall from 100,0 to 100,50: between points either side of it at 25, not at 80 (under its end), and not
    // between two on one side of it
    NavInput in;
    in.mLines.push_back(Line(100, 0, 100, 50, 1));
    EXPECT_TRUE(Domain::SightBlocked(in, false, 50, 25, 150, 25));
    EXPECT_FALSE(Domain::SightBlocked(in, false, 50, 80, 150, 80));
    EXPECT_FALSE(Domain::SightBlocked(in, false, 20, 25, 80, 25));
    // (a line of the other scale is none)
    EXPECT_FALSE(Domain::SightBlocked(in, true, 50, 25, 150, 25));
    // A line that only stops what flies (17) counts for a grenade's flight, not for sight
    NavInput fence;
    fence.mLines.push_back(Line(100, 0, 100, 50, 17));
    EXPECT_FALSE(Domain::SightBlocked(fence, false, 50, 25, 150, 25));
    EXPECT_TRUE(Domain::SightBlocked(fence, false, 50, 25, 150, 25, true));
    // (a floor too: from over it to under it)
    NavInput floor;
    floor.mLines.push_back(Line(0, 100, 200, 100, 0));
    EXPECT_TRUE(Domain::SightBlocked(floor, false, 50, 60, 150, 140));
    EXPECT_FALSE(Domain::SightBlocked(floor, false, 50, 60, 150, 90));
}

TEST(BotFlierSight, ATracksStretchesAreJoinedWhenTheirEndsAreAsNearAsAskedFor)
{
    // The Barracks' path 14: two stretches of one track with ends 3 apart (808,1442 and 811,1439)
    NavInput in;
    in.mLines.push_back(Line(786, 1350, 808, 1442, 8));
    in.mLines.push_back(Line(811, 1439, 977, 1439, 8));
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    ASSERT_TRUE(Domain::FlierTrack(in, 790, 1360, x1, y1, x2, y2));
    EXPECT_EQ(x2, 808);
    ASSERT_TRUE(Domain::FlierTrack(in, 790, 1360, x1, y1, x2, y2, nullptr, nullptr, 3));
    EXPECT_EQ(x1, 786);
    EXPECT_EQ(x2, 977);
    EXPECT_EQ(y1, 1350);
    EXPECT_EQ(y2, 1442);
}

TEST(BotFlierSight, ATasksDoorWithLeversForHubsSetsItsOwnSwitchWhenTheyAreAllOn)
{
    // The Barracks' path 14: a tasks door (its "all hubs on" a switch of the bot's own, 256 and up) whose own
    // switch is 218 and whose hubs are 208 and 210, each a lever's
    NavInput in;
    in.mLines.push_back(Line(0, 100, 600, 100, 0));
    World world;
    Entity a = MakeEntity(EntityKind::eLever, 1, 88, 80, 112, 104);
    a.mSwitch = 208;
    Entity b = MakeEntity(EntityKind::eLever, 2, 288, 80, 312, 104);
    b.mSwitch = 210;
    Entity door = MakeEntity(EntityKind::eSwitchLogic, 3, 488, 80, 512, 104);
    door.mSwitch = World::DoorSwitch(3);
    door.mState = 218;
    door.mInputs[0] = 208;
    door.mInputs[1] = 210;
    world.mEntities.push_back(a);
    world.mEntities.push_back(b);
    world.mEntities.push_back(door);
    NavGraph g;
    g.Build(in);
    const auto gives = [&g](const World& w)
    {
        const Domain d = Domain::Build(g, w, g.NodeAt(12, 100, false), nullptr);
        for (const Goap::Action& act : d.mActions)
        {
            if (d.mSteps[act.mTag].mKind == StepKind::eLogic && std::find(act.mEffects.begin(), act.mEffects.end(), Goap::Fact{Key::Switch(218), 1}) != act.mEffects.end())
            {
                EXPECT_NE(std::find(act.mPre.begin(), act.mPre.end(), Goap::Fact{Key::Switch(208), 1}), act.mPre.end());
                EXPECT_NE(std::find(act.mPre.begin(), act.mPre.end(), Goap::Fact{Key::Switch(210), 1}), act.mPre.end());
                return true;
            }
        }
        return false;
    };
    EXPECT_TRUE(gives(world));
    // Not with a hub that no lever sets (a wheel's, a lock's): those blocks are got through one switch at a time
    World wheel = world;
    wheel.mEntities[1].mKind = EntityKind::eWorkWheel;
    EXPECT_FALSE(gives(wheel));
    // Nor a logic that is no tasks door (its switch one of the game's)
    World plain = world;
    plain.mEntities[2].mSwitch = 99;
    EXPECT_FALSE(gives(plain));
}

TEST(BotFlierFlight, FlierFlight_InFoeFire_AtItsLevelEightyInFront)
{
    EXPECT_TRUE(Bot::FlierFlight::InFoeFire(2378, 1125, true, 2303, 1113));
    EXPECT_FALSE(Bot::FlierFlight::InFoeFire(2489, 1126, true, 2305, 1150));
    EXPECT_FALSE(Bot::FlierFlight::InFoeFire(2378, 1125, true, 2460, 1113));
}

TEST(BotFlierFlight, FlierFlight_InFoeFire_UnderAStandOffFoe)
{
    for (const s32 under : {40, 60, 75, 90, 110})
    {
        EXPECT_TRUE(Bot::FlierFlight::InFoeFire(2388, 1125, true, 2308, 1105 + under)) << under;
    }
    EXPECT_FALSE(Bot::FlierFlight::InFoeFire(2388, 1125, true, 2308, 1105 + 125));
}

TEST(BotFlierFlight, FlierFlight_FoeRestX_BrakesAtPointFour)
{
    EXPECT_NEAR(Bot::FlierFlight::FoeRestX(2600, -2458), 2490, 6);
    EXPECT_NEAR(Bot::FlierFlight::FoeRestX(2000, 2458), 2110, 6);
    EXPECT_EQ(Bot::FlierFlight::FoeRestX(2000, 0), 2000);
}

TEST(BotFlierFlight, FlierFlight_FoeAmbushPlace_NinetyFiveOffAndOver)
{
    s32 x = 0;
    s32 y = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeAmbushPlace(2490, 1126, true, [](s32, s32) { return true; }, x, y));
    EXPECT_GE(x, 2390);
    EXPECT_LE(x, 2398);
    EXPECT_GE(y, 1086);
    EXPECT_LE(y, 1096);
    for (const s32 speed : {500, 570, 640})
    {
        s32 frames = 0;
        s32 burstOff = 0;
        EXPECT_TRUE(Bot::FlierFlight::GrenadeMeetsBox(x, y, false, speed, 2490, 1126, frames, burstOff)) << speed;
        EXPECT_GE(burstOff, 62);
        EXPECT_GE(frames, 11);
        EXPECT_LE(frames, 15);
    }
    // nothing over its level reachable: its level, 85..88 in front
    ASSERT_TRUE(Bot::FlierFlight::FoeAmbushPlace(2490, 1126, true, [](s32, s32 ty) { return ty >= 1106; }, x, y));
    EXPECT_EQ(y, 1106);
    EXPECT_GE(x, 2490 - 88);
    EXPECT_LE(x, 2490 - 85);
    EXPECT_FALSE(Bot::FlierFlight::FoeAmbushPlace(2490, 1126, true, [](s32, s32) { return false; }, x, y));
}

TEST(BotFlierFlight, FlierFlight_GrenadeMeetsBox_NotFromAHundredAndTenAtItsLevel)
{
    for (const s32 speed : {500, 570, 640})
    {
        s32 frames = 0;
        s32 burstOff = 0;
        EXPECT_FALSE(Bot::FlierFlight::GrenadeMeetsBox(2380, 1106, false, speed, 2490, 1126, frames, burstOff)) << speed;
    }
}

TEST(BotFlierFlight, FlierFlight_FoeStandOff_SteepLineSitsFortyOverHim)
{
    const auto l = FoeTrackL();
    std::vector<std::pair<s32, s32>> at;
    ASSERT_TRUE(Bot::FlierFlight::FoeStandOff(l, 2283, 325, &at));
    ASSERT_EQ(at.size(), 1u);
    EXPECT_GE(at[0].first, 2387);
    EXPECT_LE(at[0].first, 2390);
    EXPECT_NEAR(at[0].second, 305, 1);
    EXPECT_FALSE(Bot::FlierFlight::FoeStandOff(l, 2265, 325, nullptr));
    EXPECT_TRUE(Bot::FlierFlight::FoeStandOff(l, 2316, 327, nullptr));
    EXPECT_FALSE(Bot::FlierFlight::FoeStandOff(l, 2320, 305, nullptr));
}

TEST(BotFlierFlight, FlierFlight_FoeStandOff_GentleLineEightyBeside)
{
    const auto l = FoeTrackL();
    std::vector<std::pair<s32, s32>> at;
    ASSERT_TRUE(Bot::FlierFlight::FoeStandOff(l, 2541, 313, &at));
    EXPECT_EQ(at[0].first, 2461);
    EXPECT_NEAR(at[0].second, 362, 1);
    at.clear();
    ASSERT_TRUE(Bot::FlierFlight::FoeStandOff(l, 2385, 305, &at));
    EXPECT_EQ(at[0].first, 2465);
    std::vector<Bot::NavLine> flat = {{2746, 1116, 2175, 1100, 8, -1}};
    at.clear();
    ASSERT_TRUE(Bot::FlierFlight::FoeStandOff(flat, 2303, 1113, &at));
    bool found = false;
    for (const auto& p : at)
    {
        found = found || (p.first == 2383 && std::abs(p.second - 1106) <= 1);
    }
    EXPECT_TRUE(found);
    // the line ending at 2390: no place at 2383 on it (nor at 2223)
    std::vector<Bot::NavLine> shortLine = {{2746, 1116, 2390, 1105, 8, -1}};
    EXPECT_FALSE(Bot::FlierFlight::FoeStandOff(shortLine, 2303, 1113, nullptr));
}

TEST(BotFlierFlight, FlierFlight_FoeCanHit_NotUnderTheCeilingOfTheCageRoom)
{
    const auto l = FoeTrackL();
    for (s32 x = 2300; x <= 2364; x++)
    {
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, 303)) << x;
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, 308)) << x;
    }
    EXPECT_TRUE(Bot::FlierFlight::FoeCanHit(l, 2308, 327));
    EXPECT_TRUE(Bot::FlierFlight::FoeCanHit(l, 2471, 339));
}

TEST(BotFlierFlight, FlierFlight_FoeThrowPlace_SkipsWhatItCanHit)
{
    const auto l = FoeTrackL();
    const auto always = [](s32, s32) { return true; };
    const auto safe = [&l](s32 x, s32 y) { return !Bot::FlierFlight::FoeCanHit(l, x, y); };
    s32 x = 0;
    s32 y = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeThrowPlace(2390, 335, true, -1, 80, always, x, y));
    s32 sx = 0;
    s32 sy = 0;
    if (Bot::FlierFlight::FoeThrowPlace(2390, 335, true, -1, 80, always, sx, sy, safe))
    {
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, sx, sy));
    }
    EXPECT_FALSE(Bot::FlierFlight::FoeThrowPlace(2390, 335, true, -1, 80, always, sx, sy, [](s32, s32) { return false; }));
}

TEST(BotFlierFlight, FlierFlight_FoeTrack_TheLinesOnFromTheNearest)
{
    auto l = FoeTrackL();
    l[0].mNext = 1;
    l[1].mNext = 2;
    l.push_back({0, 0, 50, 0, 8, -1});
    l.push_back({2000, 2000, 2100, 2000, 4, -1});
    EXPECT_EQ(Bot::FlierFlight::FoeTrack(l, 2475, 320).size(), 3u);
}

TEST(BotFlierFlight, FlierFlight_FoeClearPlace_BackOutOfTheBandByTwenty)
{
    const auto l = FoeTrackL();
    const auto air = [](s32 x, s32 y) { return x >= 1700 && y >= (x >= 2300 ? 303 : 323); };
    s32 x = 0;
    s32 y = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeClearPlace(l, 2285, 329, 2392, air, x, y));
    EXPECT_LE(x, 2260);
    EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, y));
    EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x + 20, y));
    ASSERT_TRUE(Bot::FlierFlight::FoeClearPlace(l, 2240, 323, 2392, air, x, y));
    EXPECT_EQ(x, 2240);
    EXPECT_EQ(y, 323);
    // a place it was lost at is not clear
    ASSERT_TRUE(Bot::FlierFlight::FoeClearPlace(l, 2240, 323, 2392, air, x, y, [](s32 px, s32) { return px > 2200; }));
    EXPECT_LE(x, 2200);
}

TEST(BotFlierFlight, FlierFlight_FoeCanHit_TheTunnelsMouth)
{
    const auto l = FoeTrackL();
    for (s32 x = 2273; x <= 2299; x++)
    {
        EXPECT_TRUE(Bot::FlierFlight::FoeCanHit(l, x, 323)) << x;
    }
    for (s32 x = 2255; x <= 2267; x++)
    {
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, 323)) << x;
    }
}

TEST(BotFlierFlight, FlierFlight_FoeOverPlace_OverTheBottomOfTheGentleLine)
{
    const auto l = FoeTrackL();
    const auto air = [](s32 x, s32 y) { return x >= 1700 && y >= (x >= 2300 ? 303 : 323); };
    s32 x = 0;
    s32 y = 0;
    s32 sx = 0;
    s32 sy = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeOverPlace(l, air, x, y, sx, sy));
    EXPECT_GE(x, 2370);
    EXPECT_LE(x, 2396);
    EXPECT_GE(y, 303);
    EXPECT_LE(y, 320);
    EXPECT_GT(sy, y);
    EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, y));
    for (const s32 speed : {500, 570, 640})
    {
        s32 frames = 0;
        s32 burstOff = 0;
        EXPECT_TRUE(Bot::FlierFlight::GrenadeMeetsBox(x, y, sx < x, speed, sx, sy + Bot::FlierFlight::kBody, frames, burstOff)) << speed;
        EXPECT_GE(burstOff, Bot::FlierFlight::kBurstLeast) << speed;
    }
    // with the ceiling at 300 everywhere (no place at 303..320 that is out of its reach)
    const auto low = [](s32 px, s32 py) { return px >= 1700 && py >= 323; };
    if (Bot::FlierFlight::FoeOverPlace(l, low, x, y, sx, sy))
    {
        EXPECT_GE(y, 323);
        EXPECT_FALSE(Bot::FlierFlight::FoeCanHit(l, x, y));
    }
}

TEST(BotFlierFlight, FlierFlight_FoeAmbushPlace_NotInItsFire)
{
    s32 x = 0;
    s32 y = 0;
    ASSERT_TRUE(Bot::FlierFlight::FoeAmbushPlace(2490, 1128, true, [](s32, s32) { return true; }, x, y));
    EXPECT_FALSE(Bot::FlierFlight::InFoeFire(2490, 1128, true, x, y));
    for (const s32 speed : {500, 570, 640})
    {
        s32 frames = 0;
        s32 burstOff = 0;
        EXPECT_TRUE(Bot::FlierFlight::GrenadeMeetsBox(x, y, false, speed, 2490, 1128, frames, burstOff)) << speed;
    }
    EXPECT_TRUE(Bot::FlierFlight::InFoeFire(2490, 1128, true, 2396, 1098));
}

TEST(BotFlierFlight, AHeldDirectionSpeedsItUpAndTheFasterItGoesTheMoreItLoses)
{
    s32 velX = 0;
    s32 velY = 0;
    // From rest: 0.7 of a pixel a frame more each frame, and nothing lost under one pixel a frame
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 70);
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 140);
    // At one whole pixel a frame it loses a quarter of its speed, at two an eighth
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 140 + 70 - 35);
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 175 + 70 - 43);
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
    ASSERT_EQ(velX, 202 + 70 - 25);
    ASSERT_EQ(velY, 0);
    // Held on, it never gets to six pixels a frame: there it is cut to 5.5
    s32 top = 0;
    for (s32 i = 0; i < 100; i++)
    {
        Bot::FlierFlight::Step(velX, velY, Bot::Btn::eRight);
        top = std::max(top, velX);
    }
    ASSERT_GE(top, 550);
    ASSERT_LT(top, 600);
    // The other way it slows down faster than it sped up, and then goes that way
    const s32 before = velX;
    Bot::FlierFlight::Step(velX, velY, Bot::Btn::eLeft);
    ASSERT_LT(velX, before - 70);
    for (s32 i = 0; i < 100; i++)
    {
        Bot::FlierFlight::Step(velX, velY, Bot::Btn::eLeft);
    }
    ASSERT_LE(velX, -500);
    ASSERT_GT(velX, -600);
}

TEST(BotFlierFlight, UpAndDownGoWithLeftAndRightAtSevenTenthsEachAndUpAndLeftWin)
{
    const s32 diagonal = Bot::FlierFlight::kSpeedUp * 707 / 1000;
    struct Case final
    {
        u32 mHeld;
        s32 mX;
        s32 mY;
    };
    const Case cases[] = {
        {
            Bot::Btn::eUp, 0, -70},
        {
            Bot::Btn::eDown, 0, 70},
        {
            Bot::Btn::eLeft, -70, 0},
        {
            Bot::Btn::eRight, 70, 0},
        {
            Bot::Btn::eUp | Bot::Btn::eLeft, -diagonal, -diagonal},
        {
            Bot::Btn::eUp | Bot::Btn::eRight, diagonal, -diagonal},
        {
            Bot::Btn::eDown | Bot::Btn::eLeft, -diagonal, diagonal},
        {
            Bot::Btn::eDown | Bot::Btn::eRight, diagonal, diagonal},
        // (both of a pair held: the game asks for up before down and left before right)
        {
            Bot::Btn::eUp | Bot::Btn::eDown, 0, -70},
        {
            Bot::Btn::eLeft | Bot::Btn::eRight, -70, 0},
        {0, 0, 0},
    };
    for (const Case& c : cases)
    {
        s32 velX = 0;
        s32 velY = 0;
        Bot::FlierFlight::Step(velX, velY, c.mHeld);
        ASSERT_EQ(velX, c.mX) << c.mHeld;
        ASSERT_EQ(velY, c.mY) << c.mHeld;
    }
}

TEST(BotFlierFlight, LetGoItStopsDeadUnderAPixelAFrameAndCoastsFromOver)
{
    s32 velX = 90;
    s32 velY = -30;
    Bot::FlierFlight::Step(velX, velY, 0);
    ASSERT_EQ(velX, 0);
    ASSERT_EQ(velY, 0);
    s32 dx = 1;
    s32 dy = 1;
    Bot::FlierFlight::Rest(90, -30, dx, dy);
    ASSERT_EQ(dx, 0);
    ASSERT_EQ(dy, 0);

    // From its top speed: what Rest says is what a flight with nothing held comes to
    velX = 550;
    velY = 0;
    Bot::FlierFlight::Rest(velX, velY, dx, dy);
    s32 x = 0;
    s32 y = 0;
    s32 frames = 0;
    while (velX != 0 || velY != 0)
    {
        FlyAFrame(x, y, velX, velY, 0);
        frames++;
    }
    ASSERT_EQ(dx, x);
    ASSERT_EQ(dy, 0);
    // (about twenty frames and fifty pixels)
    ASSERT_GT(frames, 12);
    ASSERT_LT(frames, 30);
    ASSERT_GT(x, 3000);
    ASSERT_LT(x, 7000);
    // And up and to the left as far the other way
    Bot::FlierFlight::Rest(-389, -389, dx, dy);
    ASSERT_LT(dx, -2000);
    ASSERT_EQ(dx, dy);
}

TEST(BotFlierFlight, SteeredItComesToRestAtThePlaceAskedFor)
{
    struct Case final
    {
        s32 mX;
        s32 mY;
        s32 mFrames;
    };
    // (pixels from where it starts, and the frames it may take)
    const Case cases[] = {{200, -150, 90}, {-300, 0, 90}, {0, 260, 80}, {3, 0, 12}, {-40, 35, 40}, {0, 0, 2}};
    for (const Case& c : cases)
    {
        s32 x = 100000;
        s32 y = 50000;
        s32 velX = 0;
        s32 velY = 0;
        const s32 tx = 1000 + c.mX;
        const s32 ty = 500 + c.mY;
        s32 there = -1;
        for (s32 frame = 0; frame < 200; frame++)
        {
            FlyAFrame(x, y, velX, velY, Bot::FlierFlight::Steer(x, y, velX, velY, tx, ty));
            const bool at = velX == 0 && velY == 0 && std::abs(x - tx * 100) <= Bot::FlierFlight::kNear && std::abs(y - ty * 100) <= Bot::FlierFlight::kNear;
            if (at && there < 0)
            {
                there = frame;
            }
            // (and there it stays)
            ASSERT_TRUE(at || there < 0) << c.mX << "," << c.mY << " left at " << frame;
            // It lets go in time: never more than three pixels past the place
            ASSERT_LE((x - tx * 100) * (c.mX >= 0 ? 1 : -1), 300) << c.mX << "," << c.mY << " at " << frame;
            ASSERT_LE((y - ty * 100) * (c.mY >= 0 ? 1 : -1), 300) << c.mX << "," << c.mY << " at " << frame;
        }
        ASSERT_GE(there, 0) << c.mX << "," << c.mY;
        ASSERT_LE(there, c.mFrames) << c.mX << "," << c.mY;
        ASSERT_EQ(velX, 0);
        ASSERT_EQ(velY, 0);
        ASSERT_LE(std::abs(x - tx * 100), Bot::FlierFlight::kNear);
        ASSERT_LE(std::abs(y - ty * 100), Bot::FlierFlight::kNear);
    }
}

TEST(BotFlierFlight, ItsGrenadeRisesALittleAndComesDownFurtherOffTheFurtherItFalls)
{
    // Thrown 5 over the Slig's point at 6 up, a pixel a frame slower each frame: level with the Slig again on
    // the twelfth frame, 90 under it on the twenty-first
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(0), 12);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(1), 12);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(2), 13);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(90), 21);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(100), 21);
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(101), 22);
    // (5.7 pixels a frame along)
    ASSERT_EQ(Bot::FlierFlight::GrenadeReach(90), 21 * 570 / 100);
    ASSERT_EQ(Bot::FlierFlight::GrenadeReach(0), 12 * 570 / 100);
}

TEST(BotFlierFlight, ItThrowsFromOffTheSligsLevelToEitherSideSoThatTheGrenadeComesDownOnIt)
{
    // A Slig in the middle of a wide floor: from over its head only
    const std::vector<Bot::FlierFlight::Shot> shots = Bot::FlierFlight::Shots(1000, 700, 800, 1200);
    ASSERT_EQ(shots.size(), 6u);
    for (std::size_t i = 0; i < shots.size(); i++)
    {
        const Bot::FlierFlight::Shot& shot = shots[i];
        // Over the Slig's head, facing it, as far to the side as the grenade goes while it falls to the floor
        ASSERT_LE(shot.mY, 700 - Bot::FlierFlight::kOver);
        ASSERT_EQ(shot.mFaceLeft, shot.mX > 1000);
        const s32 reach = Bot::FlierFlight::GrenadeReach(700 - shot.mY);
        ASSERT_EQ(shot.mX + (shot.mFaceLeft ? -reach : reach), 1000);
        ASSERT_EQ(shot.mLandX, 1000);
        ASSERT_EQ(shot.mFrames, Bot::FlierFlight::GrenadeFrames(700 - shot.mY));
        // (from the right, then from the left, at each height: the lowest first)
        ASSERT_EQ(shot.mFaceLeft, i % 2 == 0);
        ASSERT_EQ(shot.mY, 700 - Bot::FlierFlight::kOver - 20 * static_cast<s32>(i / 2));
    }
}

TEST(BotFlierFlight, NearAnEndOfItsFloorTheGrenadeIsFirstThrownUpOverThatEndFromUnderIt)
{
    // The grenade is over a floor 12 over the Slig's point from its fourth frame, and comes down on it on the
    // tenth
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(-Bot::FlierFlight::kUnder), 10);
    // (20 over the Slig's point is as high as it gets, on its fifth and sixth frames: down from there on the
    // seventh)
    ASSERT_EQ(Bot::FlierFlight::GrenadeFrames(-20), 7);
    // A Slig on a ledge from 950 to 1040, near both ends: from under the right end, then the left, then from
    // over its head
    const std::vector<Bot::FlierFlight::Shot> shots = Bot::FlierFlight::Shots(1000, 700, 950, 1040);
    ASSERT_EQ(shots.size(), 8u);
    ASSERT_EQ(shots[0].mX, 1040 + Bot::FlierFlight::kOut);
    ASSERT_EQ(shots[0].mY, 700 + Bot::FlierFlight::kUnder);
    ASSERT_TRUE(shots[0].mFaceLeft);
    ASSERT_EQ(shots[0].mFrames, 10);
    // (57 pixels along in ten frames: 17 in from the end)
    ASSERT_EQ(shots[0].mLandX, 1040 + Bot::FlierFlight::kOut - 57);
    ASSERT_EQ(shots[1].mX, 950 - Bot::FlierFlight::kOut);
    ASSERT_EQ(shots[1].mY, 700 + Bot::FlierFlight::kUnder);
    ASSERT_FALSE(shots[1].mFaceLeft);
    ASSERT_EQ(shots[1].mLandX, 950 - Bot::FlierFlight::kOut + 57);
    ASSERT_EQ(shots[2].mY, 700 - Bot::FlierFlight::kOver);
    // From under the floor it may throw from nearer, up to 20 out from the end: its side is 17 from its point.
    // From over the Slig's head there is one place.
    ASSERT_EQ(shots[0].mNearer, Bot::FlierFlight::kOut - Bot::FlierFlight::kOutLeast);
    ASSERT_EQ(shots[1].mNearer, 20);
    ASSERT_EQ(shots[2].mNearer, 0);
    ASSERT_EQ(shots[0].mWaitX, shots[0].mX);
    ASSERT_EQ(shots[0].mWaitY, 700 + Bot::FlierFlight::kWaitUnder);
    ASSERT_EQ(shots[2].mWaitX, shots[2].mX);
    ASSERT_EQ(shots[2].mWaitY, shots[2].mY);

    // Only the end it is near (90 at most)
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 900, 1090).size(), 7u);
    ASSERT_TRUE(Bot::FlierFlight::Shots(1000, 700, 900, 1090)[0].mFaceLeft);
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 910, 1091).size(), 7u);
    ASSERT_FALSE(Bot::FlierFlight::Shots(1000, 700, 910, 1091)[0].mFaceLeft);
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 909, 1091).size(), 6u);
    // And not onto a floor too short for the grenade to come down on
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 990, 1006).size(), 6u);
    ASSERT_EQ(Bot::FlierFlight::Shots(1000, 700, 990, 1007).size(), 8u);
}

// AE, saving them, the Brewery: on a path where a flying Slig is had (to bomb Sligs, to pull a lever), the healing ring
// is got only once all of that is done: its spawner's lever lets it out, and it shoots him on his way to the giver.
// Zulag 11: Lever#1004 pulled, then "Get the healing ring from Mudokon#2001" died 8 times and was given up.
// AE, saving them, the Brewery's path 15, Secret 27: the healing ring of Mudokon#3006 only once the Glukkon has said "Do it"
// to the voice lock of switch 113 that drops the sick ones ("Return to the tear extractor machine and talk to the Glukkon
// Voice Lock ... Get Abe to run back to the Mudokons, picking up the yellow chant ring"); not on another path
// AE, saving them, the Brewery's path 15, Secret 27: the floor of 460's Slig furthest right is taken over from the lock's
// floor of 340 once the lock is answered, to shoot the others, and the ring is got only once it is gone ("Get a Slig and
// have him shoot all the others"). Not in another path, nor once it is gone.
TEST(BotFlierTargets, ASligUnderASecurityOrbIsOneForTheFlyingSligWithThePlacesToThrowFrom)
{
    const NavInput in = FlierColumn();
    World world = FlierColumnWorld();
    const std::vector<Domain::FlierTarget> targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 1001u);
    EXPECT_EQ(targets[0].mX, 200);
    EXPECT_EQ(targets[0].mFloorY, 440);
    EXPECT_TRUE(targets[0].mNeeds.empty());
    // From under the right end of its ledge (it is 40 from it; the left end is too far), then from over its head
    // to either side at three heights
    ASSERT_EQ(targets[0].mShots.size(), 7u);
    EXPECT_EQ(targets[0].mShots[0].mX, 240 + FlierFlight::kOut);
    EXPECT_EQ(targets[0].mShots[0].mY, 440 + FlierFlight::kUnder);
    EXPECT_TRUE(targets[0].mShots[0].mFaceLeft);
    EXPECT_EQ(targets[0].mShots[1].mY, 440 - FlierFlight::kOver);

    // Not one he can take over himself (no orb on its screen), one that is dead, one the grenades did not get,
    // or one further from the spawner than a flight
    World noOrb = FlierColumnWorld();
    noOrb.mEntities[2].mY1 = 30;
    noOrb.mEntities[2].mY2 = 54;
    EXPECT_TRUE(Domain::FlierTargets(in, noOrb, noOrb.mEntities[0]).empty());
    World gone = FlierColumnWorld();
    gone.mEntities[1].mGone = true;
    EXPECT_TRUE(Domain::FlierTargets(in, gone, gone.mEntities[0]).empty());
    World killed = FlierColumnWorld();
    killed.mFleechKilled.insert(1001);
    EXPECT_TRUE(Domain::FlierTargets(in, killed, killed.mEntities[0]).empty());
    World given = FlierColumnWorld();
    given.mNoBomb.insert(1001);
    EXPECT_TRUE(Domain::FlierTargets(in, given, given.mEntities[0]).empty());
    // (twice a flight for a Slig, Domain::FlierTargets: Zulag 11's are four screens down from the spawner)
    World far = FlierColumnWorld();
    far.mEntities[0].mX1 += 2500;
    far.mEntities[0].mX2 += 2500;
    EXPECT_TRUE(Domain::FlierTargets(in, far, far.mEntities[0]).empty());
    // (a Slig a spawner makes is not there to be thrown at)
    World spawned = FlierColumnWorld();
    spawned.mEntities[1].mSwitch = 40;
    EXPECT_TRUE(Domain::FlierTargets(in, spawned, spawned.mEntities[0]).empty());
}

TEST(BotFlierTargets, AGrenadeIsNotThrownUpUnderATrapDoorThatIsShut)
{
    // A trap door from the end of the ledge on: the grenade thrown from under the end would come up under it
    NavInput in = FlierColumn();
    NavFeature door;
    door.mKind = FeatureKind::eTrapDoor;
    door.mX1 = 240;
    door.mY1 = 440;
    door.mX2 = 300;
    door.mY2 = 460;
    door.mSwitch = 50;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    World world = FlierColumnWorld();
    std::vector<Domain::FlierTarget> targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    for (const FlierFlight::Shot& shot : targets[0].mShots)
    {
        EXPECT_LE(shot.mY, 440 - FlierFlight::kOver);
    }
    EXPECT_EQ(targets[0].mShots.size(), 6u);
    // Open, it is
    world.mSwitches[50] = 1;
    targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    ASSERT_EQ(targets[0].mShots.size(), 7u);
    EXPECT_EQ(targets[0].mShots[0].mY, 440 + FlierFlight::kUnder);
}

TEST(BotFlierTargets, WithAnElectricWallByTheOnlyPlaceToThrowFromTheWallIsToBeOffFirst)
{
    // A ceiling over the ledge's screen keeps the flying Slig from over the Slig's head: the place under the end
    // of the ledge is the only one. An electric wall stands 20 from it.
    NavInput in = FlierColumn();
    in.mLines.push_back(Line(0, 400, 375, 400, 3));
    NavFeature wall;
    wall.mKind = FeatureKind::eBarrier;
    wall.mX1 = 288;
    wall.mY1 = 440;
    wall.mX2 = 312;
    wall.mY2 = 520;
    wall.mSwitch = 50;
    wall.mStartClosed = true;
    in.mFeatures.push_back(wall);
    World world = FlierColumnWorld();
    std::vector<Domain::FlierTarget> targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_TRUE(targets[0].mShots.empty());
    ASSERT_EQ(targets[0].mNeeds.size(), 1u);
    EXPECT_EQ(targets[0].mNeeds[0], (std::pair<s32, s32>{50, 1}));
    // Off: thrown from there as things are
    world.mSwitches[50] = 1;
    targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mShots.size(), 1u);
    EXPECT_TRUE(targets[0].mNeeds.empty());
    // A wall no switch turns off: no place at all, and the Slig is not one for the flying Slig
    in.mFeatures[0].mSwitch = 0;
    world.mSwitches[50] = 0;
    EXPECT_TRUE(Domain::FlierTargets(in, world, world.mEntities[0]).empty());
    // And one far from the place is nothing to it
    in.mFeatures[0].mSwitch = 50;
    in.mFeatures[0].mX1 = 340;
    in.mFeatures[0].mX2 = 364;
    targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mShots.size(), 1u);
}

TEST(BotFlierTargets, AWayThroughTheAirKeepsToTheScreensThePathHas)
{
    const NavInput in = FlierColumn();
    std::vector<std::pair<s32, s32>> corners;
    // Up the column, round the end of the ledge
    ASSERT_TRUE(Domain::FlierWay(in, false, 200, 600, 100, 300, nullptr, corners));
    ASSERT_FALSE(corners.empty());
    EXPECT_EQ(corners.back(), (std::pair<s32, s32>{100, 300}));
    // To the screen beside the bottom one, where the path has nothing: no
    EXPECT_FALSE(Domain::FlierWay(in, false, 200, 600, 500, 600, nullptr, corners));
    EXPECT_TRUE(corners.empty());
    // With something of the path there, it does
    NavInput wider = in;
    wider.mLines.push_back(Line(375, 700, 750, 700, 0));
    EXPECT_TRUE(Domain::FlierWay(wider, false, 200, 600, 500, 600, nullptr, corners));
    // Not through what is shut
    const std::vector<NavLine> shut{Line(300, 500, 300, 700, 1)};
    EXPECT_FALSE(Domain::FlierWay(wider, false, 200, 600, 500, 600, &shut, corners));
}

TEST(BotFlierFlight, ALeverIsPulledFromACellAndABitToEitherSideOfItFacingIt)
{
    // The lever stands at 2137 on the floor at 460. From its left the flying Slig faces right, 46 from it and 23
    // over the floor; from its right it faces left. It waits where it pulls from.
    const Bot::FlierFlight::Shot left = Bot::FlierFlight::LeverPull(2137, 460, false);
    EXPECT_EQ(left.mX, 2137 - Bot::FlierFlight::kLeverAlong);
    EXPECT_EQ(left.mY, 460 - Bot::FlierFlight::kLeverOver);
    EXPECT_FALSE(left.mFaceLeft);
    EXPECT_EQ(left.mWaitX, left.mX);
    EXPECT_EQ(left.mWaitY, left.mY);
    EXPECT_EQ(left.mNearer, 0);
    const Bot::FlierFlight::Shot right = Bot::FlierFlight::LeverPull(2137, 460, true);
    EXPECT_EQ(right.mX, 2137 + 46);
    EXPECT_EQ(right.mY, 437);
    EXPECT_TRUE(right.mFaceLeft);
    EXPECT_EQ(right.mWaitX, right.mX);
    EXPECT_EQ(right.mWaitY, right.mY);
}

TEST(BotFlierTargets, AWayThroughTheAirKeepsTheFlyingSligsSidesClearOfTheEndsOfFloors)
{
    // A room from 400 to 775 with a ledge from 400 to 600 at 300
    NavInput in;
    in.mLines.push_back(Line(400, 500, 775, 500, 0));
    in.mLines.push_back(Line(400, 20, 775, 20, 3));
    in.mLines.push_back(Line(400, 20, 400, 500, 1));
    in.mLines.push_back(Line(775, 20, 775, 500, 2));
    in.mLines.push_back(Line(400, 300, 600, 300, 0));
    std::vector<std::pair<s32, s32>> corners;
    // Straight up five pixels past the end of the ledge its point is clear of it and its side is not: round, then
    ASSERT_TRUE(Domain::FlierWay(in, false, 605, 400, 605, 200, nullptr, corners));
    EXPECT_GT(corners.size(), 1u);
    s32 out = 0;
    for (const std::pair<s32, s32>& corner : corners)
    {
        out = std::max(out, corner.first);
    }
    EXPECT_GE(out, 620);
    // (25 past it, it goes straight up)
    ASSERT_TRUE(Domain::FlierWay(in, false, 625, 400, 625, 200, nullptr, corners));
    EXPECT_EQ(corners.size(), 1u);

    // With a floor 20 under the ledge there is no flying in under the ledge from beside it: it is 31 high
    in.mLines.push_back(Line(400, 320, 775, 320, 0));
    EXPECT_FALSE(Domain::FlierWay(in, false, 700, 310, 560, 310, nullptr, corners));
    // (along beside the ledge's end at that height it does fly)
    EXPECT_TRUE(Domain::FlierWay(in, false, 700, 310, 640, 310, nullptr, corners));
}

TEST(BotFlierTargets, APlaceToThrowFromIsOneItCanGetUpToAndOnTheSligsOwnScreen)
{
    // A floor from 250 to 300 at 460, between where it would wait under the end of the Slig's ledge (476) and
    // where it would throw from (452): from over the Slig's head only
    NavInput in = FlierColumn();
    in.mLines.push_back(Line(250, 460, 300, 460, 0));
    World world = FlierColumnWorld();
    std::vector<Domain::FlierTarget> targets = Domain::FlierTargets(in, world, world.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mShots.size(), 6u);
    for (const FlierFlight::Shot& shot : targets[0].mShots)
    {
        EXPECT_LE(shot.mY, 440 - FlierFlight::kOver);
    }

    // A Slig on a ledge at 300, 40 under the top of its screen: over its head is the next screen, where a
    // grenade thrown finds no Slig. From under the end of the ledge only.
    NavInput high;
    high.mLines.push_back(Line(0, 700, 375, 700, 0));
    high.mLines.push_back(Line(0, 300, 240, 300, 0));
    high.mLines.push_back(Line(300, 100, 375, 100, 0));
    World top = FlierColumnWorld();
    top.mEntities[1].mY1 = 280;
    top.mEntities[1].mY2 = 304;
    targets = Domain::FlierTargets(high, top, top.mEntities[0]);
    ASSERT_EQ(targets.size(), 1u);
    ASSERT_EQ(targets[0].mShots.size(), 1u);
    EXPECT_EQ(targets[0].mShots[0].mY, 300 + FlierFlight::kUnder);
}

TEST(BotFliers, AFlyingSligWhoseTrackIsAScreenAndMoreOffIsNoThreat)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 3000, 200, 0));
    in.mLines.push_back(Line(1500, 1000, 2500, 1000, 8));
    FlierAt flier;
    flier.mX = 2000;
    flier.mY = 1015;
    // Him 800 over its track and 700 left of its end, nothing to do near it
    EXPECT_TRUE(Domain::FlierFar(in, flier, 800, 200, nullptr));
    NavNode next;
    next.mX = 600;
    next.mY = 200;
    EXPECT_TRUE(Domain::FlierFar(in, flier, 800, 200, &next));
    // The next thing he has to do is under its track: it is one
    next.mX = 2000;
    next.mY = 1100;
    EXPECT_FALSE(Domain::FlierFar(in, flier, 800, 200, &next));
    // (or he is within a screen of the track's end himself, either way)
    EXPECT_FALSE(Domain::FlierFar(in, flier, 1200, 1000, nullptr));
    EXPECT_TRUE(Domain::FlierFar(in, flier, 1100, 1000, nullptr));
    EXPECT_FALSE(Domain::FlierFar(in, flier, 2000, 760, nullptr));
    EXPECT_TRUE(Domain::FlierFar(in, flier, 2000, 730, nullptr));
    // (a flier with no track found is not said to be far)
    in.mLines.pop_back();
    EXPECT_FALSE(Domain::FlierFar(in, flier, 800, 200, nullptr));
}

// A flying Slig that goes round a track (the Mines' path 7's, in 302 or 303 frames): its round is found from what was
// seen of it with frames missed, and where it will be is where it was a round before. One that hangs still, or one
// seen elsewhere than its round has it, is not known.
TEST(BotFliers, FlierClockFindsTheRoundWithFramesMissedAndForgetsAFlierThatLeftIt)
{
    // Round of 302.5 frames: there and back along 300 pixels, a frame of 2 pixels
    const auto place = [](s32 frame, s32& x, s32& y, bool& left)
    {
        const double phase = std::fmod(frame / 302.5, 1.0);
        const double along = phase < 0.5 ? phase * 2.0 : 2.0 - phase * 2.0;
        x = 1250 + static_cast<s32>(along * 300.0);
        y = 580;
        left = phase >= 0.5;
    };
    FlierClock clock;
    std::vector<FlierAt> fliers(1);
    fliers[0].mEntity = 12005;
    for (s32 frame = 100; frame < 600; frame += (frame % 7 == 0 ? 5 : 1))
    {
        place(frame, fliers[0].mX, fliers[0].mY, fliers[0].mFacingLeft);
        clock.See(frame, fliers);
    }
    const s32 round = clock.Round(12005);
    EXPECT_TRUE(round == 302 || round == 303) << round;
    s32 x = 0;
    s32 y = 0;
    bool left = false;
    for (s32 ahead : {0, 40, 150, 290})
    {
        s32 wx = 0;
        s32 wy = 0;
        bool wleft = false;
        place(599 + ahead, wx, wy, wleft);
        ASSERT_TRUE(clock.At(12005, 599 + ahead, x, y, left)) << ahead;
        EXPECT_LE(std::abs(x - wx), 6) << ahead;
    }
    EXPECT_FALSE(clock.At(999, 650, x, y, left));

    // Seen off its round: not known again until it has gone round again
    fliers[0].mX = 1700;
    fliers[0].mY = 400;
    clock.See(600, fliers);
    EXPECT_EQ(clock.Round(12005), 0);
    EXPECT_FALSE(clock.At(12005, 650, x, y, left));

    // Gone back to an earlier frame (a rewind): what was seen after it is let go, and a hundred frames are too few for
    // its round
    FlierClock again;
    for (s32 frame = 100; frame < 600; frame++)
    {
        place(frame, fliers[0].mX, fliers[0].mY, fliers[0].mFacingLeft);
        again.See(frame, fliers);
    }
    place(200, fliers[0].mX, fliers[0].mY, fliers[0].mFacingLeft);
    again.See(200, fliers);
    EXPECT_EQ(again.Round(12005), 0);

    // A round with a stop of 150 frames on the way (it stops when Abe speaks): where it goes on from is matched by
    // where it is, not by the time
    const auto stopping = [&place](s32 frame, s32& x, s32& y, bool& left)
    {
        place(frame >= 700 ? std::max(700, frame - 150) : frame, x, y, left);
    };
    FlierClock stops;
    for (s32 frame = 100; frame < 1000; frame++)
    {
        stopping(frame, fliers[0].mX, fliers[0].mY, fliers[0].mFacingLeft);
        stops.See(frame, fliers);
    }
    for (s32 ahead : {20, 60, 120})
    {
        s32 wx = 0;
        s32 wy = 0;
        bool wleft = false;
        stopping(999 + ahead, wx, wy, wleft);
        ASSERT_TRUE(stops.At(12005, 999 + ahead, x, y, left)) << ahead;
        EXPECT_LE(std::abs(x - wx), 6) << ahead;
    }

    // Hanging still: no round
    std::vector<FlierClock::Seen> still;
    for (s32 frame = 0; frame < 500; frame++)
    {
        still.push_back({frame, 1544, 580, false});
    }
    EXPECT_EQ(FlierClock::RoundOf(still), 0);
}

// Zulag 8's pen of switch 22, cut down: its lever (875..952) between the pen's walls at 850 and 975. Saving them in the
// Brewery's path 3, a flying Slig pulls it from 22 to its left or 20 to its right (it finds the lever 25..50 ahead and goes to
// it by itself), which leaves room for its side and its run in; anywhere else from the usual 46.
// Zulag 2's Lever#2002 (1600..1676 at 860), cut down: walls 38 to its left and 14 to its right. Saving them in the Brewery's
// Zulag 2, a flying Slig pulls it from the near side of the wall it can't go through, 30 past it; from its left as for path 3.
// Elsewhere, from the usual 46, which on its left the wall held it short of (z2/runs/r26_s1).
// A place to throw from within 16 of the side of its screen that the flying Slig comes from (Zulag 2: Mine#4002 at 1987
// from 1879, 4 into the screen of 1875..2250, from the spawner at 1825, z2/runs/r28_s1); from the other side, or within
// its screen, not
TEST(BotFlierTargets, APlaceToThrowFromJustInAtTheSideComeFromIsKnown)
{
    EXPECT_TRUE(Domain::AtScreenEdge(1879, 1825, 375));
    EXPECT_FALSE(Domain::AtScreenEdge(1879, 2100, 375));
    EXPECT_FALSE(Domain::AtScreenEdge(1879, 2400, 375));
    EXPECT_FALSE(Domain::AtScreenEdge(1891, 1585, 375));
    EXPECT_FALSE(Domain::AtScreenEdge(2245, 1585, 375));
    EXPECT_TRUE(Domain::AtScreenEdge(2245, 2400, 375));
}

// Zulag 2's mine row, cut down: the floor of 1800..1975 at 1140 over the mines' floor of 1240. A flying Slig that threw from
// 60 over the mines has room to rise out of their blast past the end of that floor, not under it (z2/runs/t32)
TEST(BotFlierTargets, AFlyingSligHasRoomToRiseOutOfAMinesBlastOnlyWhereNothingIsOverIt)
{
    NavInput in;
    in.mLines.push_back(Line(1600, 1240, 2400, 1240, 0));
    in.mLines.push_back(Line(1800, 1140, 1975, 1140, 0));
    in.mLines.push_back(Line(1975, 1020, 1975, 1140, 1));
    EXPECT_FALSE(Domain::FlierRoomAbove(in, false, 1895, 1180));
    EXPECT_FALSE(Domain::FlierRoomAbove(in, false, 1990, 1180));
    EXPECT_TRUE(Domain::FlierRoomAbove(in, false, 2095, 1180));
    EXPECT_TRUE(Domain::FlierRoomAbove(in, false, 2245, 1180));
}

// Zulag 8's gate of switch 27, cut down: a slam door across the bottom screen of FlierColumn between the spawner and a place
// to the right of it. The switch that opens it is one an action sets: that is a gate something here opens, and the way to
// the place is had with it open, wanting that switch and no other.
TEST(BotFlierTargets, AFlyingSligsWayPastAGateSomethingOpensWantsThatGatesSwitch)
{
    NavInput in = FlierColumn();
    NavFeature door = Feature(FeatureKind::eBarrier, 280, 0, 304, 700);
    door.mSwitch = 27;
    door.mStartClosed = true;
    in.mFeatures.push_back(door);
    World world;
    Goap::Action pull;
    pull.mEffects.push_back({Key::Switch(27), 1});
    Goap::Action other;
    other.mEffects.push_back({Key::Switch(28), 1});
    EXPECT_TRUE(Domain::FlierOpens(in, world, false, {other}).empty());
    const std::map<s32, s32> opens = Domain::FlierOpens(in, world, false, {pull, other});
    ASSERT_EQ(opens.size(), 1u);
    EXPECT_EQ(opens.at(27), 1);
    // (open already: nothing)
    world.mSwitches[27] = 1;
    EXPECT_TRUE(Domain::FlierOpens(in, world, false, {pull}).empty());
    world.mSwitches[27] = 0;
    std::vector<std::pair<s32, s32>> corners;
    const std::vector<NavLine> shut = FartFlight::Gates(in, false, &world);
    EXPECT_FALSE(Domain::FlierWay(in, false, 200, 612, 340, 650, &shut, corners, &world));
    std::map<s32, s32> set{{27, 1}, {28, 1}};
    EXPECT_TRUE(Domain::FlierOpensWayTo(in, world, false, 200, 612, {{340, 650}}, set));
    ASSERT_EQ(set.size(), 1u);
    EXPECT_EQ(set.at(27), 1);
    std::map<s32, s32> none{{28, 1}};
    EXPECT_FALSE(Domain::FlierOpensWayTo(in, world, false, 200, 612, {{340, 650}}, none));
    EXPECT_TRUE(none.empty());
}

// Zulag 8's Slogs, let out on the bottom floor (720) as he goes: those within 80 of each other are one stretch, at their
// middle; one upstairs is none of them.
TEST(BotFlierTargets, TheSlogsOfTheBottomFloorAreStretchesForAFlyingSligToThrowAt)
{
    World world;
    for (const s32 x : {2525, 1816, 1059, 1800})
    {
        SlogAt slog;
        slog.mX = x;
        slog.mY = 719;
        world.mSlogs.push_back(slog);
    }
    SlogAt up;
    up.mX = 1450;
    up.mY = 460;
    world.mSlogs.push_back(up);
    const std::vector<std::pair<s32, s32>> stretches = Domain::PenSlogs(world);
    ASSERT_EQ(stretches.size(), 3u);
    EXPECT_EQ(stretches[0], std::make_pair(1059, 719));
    EXPECT_EQ(stretches[1], std::make_pair(1808, 719));
    EXPECT_EQ(stretches[2], std::make_pair(2525, 719));
    EXPECT_TRUE(Domain::PenSlogs(World{}).empty());
}

// Zulag 2, cut down: an electric wall of switch 8 on his floor inside the zone of an invisible switch that toggles 8 over
// and over while he is in it (InvisibleSwitch::VUpdate), so the wall is on and off by turns. Saving them in the Brewery, the
// way through it waits on nothing (the GoToTask times it) and a flying Slig's way is not kept from it (FlierBombTask
// waits for it to go off); elsewhere, or not saving them, it is a wall that switch 8 shuts as ever.
// Zulag 2's pair, cut down: two Mudokons on a trap door (switch 7) on a ledge that only a floor he can't get to leads onto.
// In the Brewery, saving them, each is rescued from the floor under the trap door, once it is open; not elsewhere.
// Zulag 2's lever of switch 4, cut down: a lever on no floor of his, out in the air, that a spawner's flying Slig flies to.
// In the Brewery, saving them, the flying Slig pulls it for him; not elsewhere.
// Zulag 2's rows of mines, cut down: two mines 25 apart on the ledge. A grenade's blast at one sets off the other
// (AirExplosion, Mine::VTakeDamage): in the Brewery, saving them, the flying Slig's bombing of either gives both.
// Zulag 2's row of three mines, cut down: of the running jumps back over it, the one that runs onto a mine first waits on
// that mine and another clears it. In the Brewery, saving them, both are kept, so the way back waits on no mine.
// Zulag 2's take-over place, cut down: a spawner at the left end of a track three screens long, a shadow on its own screen
// and two further along. Saving them in Zulag 2, its flying Slig is taken over from the hidden cell furthest from it
// sideways, off its screen ("run left from the flying Sligs ... possess a flying Slig from safety here"); elsewhere from the
// first hidden cell, the one on its screen.
// Zulag 2's spawners of switch 6, cut down: the timer turns 6 on and off again, and the flying Slig it let out is about.
// Saving them in Zulag 2, the spawner is not written off while that one is out: it is still the one to take over.
// Zulag 2's last two rows of mines, cut down: the floor at 1240 with mines at 1975..2024 and 2100..2149. Saving them in
// Zulag 2 there are running jumps left over both at a run, 2237 to 2062 (off at 2162) and 2062 to 1937 (off at 2037);
// not elsewhere.
// (AE, the Barracks' path 14, Secret 20: the moving bombs of sw75 and sw76 parked at the ends of their tracks, 1348,464 and
// 1673,459, are each blown up by a grenade from under a block, so that Abe can walk the floor under them. Measured, i15_s2: a
// grenade leaves 5 over the flown point, so from 1571,397 it hit the side of the block of 1625..1675,380..400.)
TEST(BotFlierFlight, Secret20ParkedBombGrenadesComeDownByThemAtAnySpeed)
{
    s32 downX = 0;
    EXPECT_FALSE(GrenadeDownBy(1571, 397, 570, 1625, 1675, 380, 400, 480, downX));
    for (s32 speed = 500; speed <= 640; speed += 10)
    {
        // sw76's from 1565,416: under the block, down within 40 of it, and 85 or more off the flying Slig
        ASSERT_TRUE(GrenadeDownBy(1565, 416, speed, 1625, 1675, 380, 400, 480, downX)) << speed;
        EXPECT_LE(std::abs(downX - 1673), 40) << speed;
        EXPECT_GE(downX - 1565, 85) << speed;
        // sw75's from 1225,395: under the foot of the block of 1325..1350,340..420
        ASSERT_TRUE(GrenadeDownBy(1225, 395, speed, 1325, 1350, 340, 420, 480, downX)) << speed;
        EXPECT_LE(std::abs(downX - 1348), 40) << speed;
        EXPECT_GE(downX - 1225, 85) << speed;
    }
}

TEST(BotFlierSpawner, ASpawnerOffAfterALossIsWaitedForAsLongWithNoFlyingSligAboutAsWithAnother)
{
    // saving them: none about 400, as with another about that is the only one it waits on; not saving: none about 90
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(true, false, false), 400);
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(false, false, false), 90);
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(true, true, true), 400);
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(true, true, false), -1);
    ASSERT_EQ(::Bot::FlierBombTask::SpawnerOffWait(false, true, false), -1);
}

TEST(BotFlierSpawner, TheFoeFireRulesAreForALeverErrandOnly)
{
    ASSERT_TRUE(::Bot::FlierBombTask::FireRulesApply(true, false));
    ASSERT_FALSE(::Bot::FlierBombTask::FireRulesApply(false, true));
    ASSERT_FALSE(::Bot::FlierBombTask::FireRulesApply(false, false));
    ASSERT_FALSE(::Bot::FlierBombTask::FireRulesApply(true, true));
}

TEST(BotFlierSpawner, AFlyingSligIsKeptOnlyForThePlansVeryNextStep)
{
    const std::vector<std::string> far = {"Open SligLock#9002 sw181 with the flying Slig of FlierSpawner#9001", "Cross walk 1237,980->1262,980",
                                          "Bomb Sligs #4006 with the flying Slig of FlierSpawner#9001 from 1137,980"};
    ASSERT_FALSE(::Bot::Bot::PlanNextNames(far, "FlierSpawner#9001 "));
    const std::vector<std::string> next = {"Have the flying Slig of FlierSpawner#11006 pull Lever#7001 sw23 on",
                                           "Have the flying Slig of FlierSpawner#11006 throw at the Slogs at 1059,719"};
    ASSERT_TRUE(::Bot::Bot::PlanNextNames(next, "FlierSpawner#11006 "));
    ASSERT_FALSE(::Bot::Bot::PlanNextNames(next, "FlierSpawner#9007 "));
    ASSERT_FALSE(::Bot::Bot::PlanNextNames({"Cross walk"}, "FlierSpawner#11006 "));
}

TEST(BotFlierSpawner, AFlyingSligStillHeldWithNoStepLeftForItIsBurstBeforeHisOwnSteps)
{
    const std::vector<std::string> own = {"Cross walk 1237,980->1262,980", "Exit 1012,620"};
    ASSERT_TRUE(::Bot::Bot::FlierLeftOver(true, "go to", own));
    ASSERT_FALSE(::Bot::Bot::FlierLeftOver(false, "go to", own));
    ASSERT_FALSE(::Bot::Bot::FlierLeftOver(true, "Open SligLock#9002 with the flying Slig of #9001", own));
    const std::vector<std::string> later = {"Cross walk 1237,980->1262,980", "Bomb Sligs #4006 with the flying Slig of FlierSpawner#9001"};
    ASSERT_FALSE(::Bot::Bot::FlierLeftOver(true, "go to", later));
}

TEST(BotFlierFlight, AGrenadeIsThrownFromWhereverItComesDownByItsTargetNotOnlyFromTheSpotSteeredTo)
{
    // The bomb parked at 1673,459, thrown at from 1565,416: from the rest 11 right of that spot it comes down within 20,20
    ASSERT_TRUE(::Bot::FlierFlight::GrenadeComesDownBy(1576, 419, false, 18, 1673, 459, 20, 20));
    // and from 60 further right it does not
    ASSERT_FALSE(::Bot::FlierFlight::GrenadeComesDownBy(1636, 419, false, 18, 1673, 459, 20, 20));
}

// AE, saving them, the Barracks' path 14, Secret 20: the grenade at the parked moving bomb of 1673,459 thrown from 1573,414 bounced off
// what is short of it (1585,400, 1623,397, back to 1609,427) and the bomb was "still there after the grenade" and gone on from, to
// kill Abe on his run. It is thrown at again, from a place the arc clears and not from one that missed.
TEST(BotFlierFlight, AGrenadeThatMissedTheParkedBombIsThrownAgainFromAPlaceThatClears)
{
    using ::Bot::FlierFlight;
    // (the arc meets a block's side unless it goes by lower than 418)
    const auto arcClear = [](s32, s32 y)
    {
        return y >= 418;
    };
    const std::vector<std::array<s32, 2>> none;
    s32 x = 0;
    s32 y = 0;
    FlierFlight::ParkedBombSpot(1565, 416, 1673, 459, none, 0, arcClear, x, y);
    EXPECT_GE(y, 418);
    EXPECT_TRUE(FlierFlight::GrenadeComesDownBy(x, y, false, 18, 1673, 459, 20, 20)) << x << "," << y;
    // (not from where one missed)
    const std::vector<std::array<s32, 2>> missed{{x, y}};
    s32 x2 = 0;
    s32 y2 = 0;
    FlierFlight::ParkedBombSpot(1565, 416, 1673, 459, missed, 1, arcClear, x2, y2);
    EXPECT_FALSE(FlierFlight::NearMissed(missed, x2, y2)) << x2 << "," << y2;
    // (lower than the miss and no further left of it)
    EXPECT_GT(y2, y) << x2 << "," << y2;
    EXPECT_GE(x2, x) << x2 << "," << y2;
    EXPECT_GE(y2, 418);
    EXPECT_TRUE(FlierFlight::GrenadeComesDownBy(x2, y2, false, 18, 1673, 459, 20, 30));
    // (a spot that is clear is kept)
    s32 x3 = 0;
    s32 y3 = 0;
    FlierFlight::ParkedBombSpot(1565, 416, 1673, 459, none, 0, [](s32, s32) { return true; }, x3, y3);
    EXPECT_EQ(x3, 1565);
    EXPECT_EQ(y3, 416);
    // (none clear: the usual place moved on by the tries)
    FlierFlight::ParkedBombSpot(1565, 416, 1673, 459, none, 2, [](s32, s32) { return false; }, x3, y3);
    EXPECT_EQ(x3, 1571);
    EXPECT_EQ(y3, 426);
    // (a bomb still there is thrown at again, three throws in all; one that is gone is not)
    EXPECT_TRUE(FlierFlight::ThrowAgain(true, 0));
    EXPECT_TRUE(FlierFlight::ThrowAgain(true, 1));
    EXPECT_FALSE(FlierFlight::ThrowAgain(true, 2));
    EXPECT_FALSE(FlierFlight::ThrowAgain(false, 0));
}

TEST(BotFlierCover, AHopFromCoverToCoverThatLostTheFlyingSligIsNotFlownAgainButTheOtherWayIs)
{
    const std::vector< ::Bot::FlierLostHop> lost{{1621, 1431, 1772, 1437}};
    ASSERT_TRUE(::Bot::Bot::HopWasLost(lost, 1621, 1431, 1772, 1437));
    ASSERT_TRUE(::Bot::Bot::HopWasLost(lost, 1640, 1440, 1760, 1430));
    ASSERT_FALSE(::Bot::Bot::HopWasLost(lost, 1772, 1437, 1621, 1431));
    ASSERT_FALSE(::Bot::Bot::HopWasLost(lost, 1621, 1431, 1900, 1437));
    ASSERT_FALSE(::Bot::Bot::HopWasLost({}, 1621, 1431, 1772, 1437));
}

TEST(BotFlierFlight, AGrenadeThatPassesThroughAnOrbIsThrownAtItFromBesideNotFromUnderIt)
{
    // The orb at 1091,1040: from 91 left of it and 40 over it, facing it, a grenade passes through it
    ASSERT_TRUE(::Bot::FlierFlight::GrenadeMeets(1000, 1000, false, 25, 1091, 1040, 8));
    // facing away from it it does not
    ASSERT_FALSE(::Bot::FlierFlight::GrenadeMeets(1000, 1000, true, 25, 1091, 1040, 8));
    // nor from 30 straight under it
    ASSERT_FALSE(::Bot::FlierFlight::GrenadeMeets(1091, 1070, false, 25, 1091, 1040, 8));
    ASSERT_FALSE(::Bot::FlierFlight::GrenadeMeets(1091, 1070, true, 25, 1091, 1040, 8));
}

TEST(BotFlierCover, WithItsHopsCutTheFlyingSligWaitsInCoverRatherThanFlyOnInTheOpen)
{
    // Hops cut and saving them: it waits in cover, and leaves after the 3000 frames, or at once with the margin of a lost hop
    EXPECT_FALSE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, true, 0));
    EXPECT_FALSE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, true, 2999));
    EXPECT_TRUE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, true, 3000));
    EXPECT_TRUE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, true, 0, true));
    // No hop cut, or not saving them: as it was
    EXPECT_TRUE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(true, false, 0));
    EXPECT_TRUE(::Bot::FlierBombTask::LeavesCoverWithNoPlan(false, true, 0));
}

TEST(BotFlierCover, TheWaitInCoverWithHopsCutIsWaitedOnceNotBegunAgainWhenItEnds)
{
    s32 held = 0;
    s32 waited = 0;
    for (s32 i = 0; i < 4000; i++)
    {
        const bool waits = ::Bot::FlierBombTask::NoPlanWaitStep(true, true, held);
        if (i < 3000)
        {
            EXPECT_TRUE(waits) << i;
        }
        else
        {
            EXPECT_FALSE(waits) << i;
        }
        waited += waits ? 1 : 0;
    }
    EXPECT_EQ(3000, waited);
    held = 0;
    EXPECT_FALSE(::Bot::FlierBombTask::NoPlanWaitStep(true, false, held));
    EXPECT_EQ(0, held);
    EXPECT_FALSE(::Bot::FlierBombTask::NoPlanWaitStep(false, true, held));
    EXPECT_EQ(0, held);
}

TEST(BotFlierFlight, ThePlaceAGrenadeIsThrownAtAnOrbFromFacesTheOrb)
{
    for (s32 first : {-1, 1})
    {
        s32 x = 0;
        s32 y = 0;
        bool left = false;
        ASSERT_TRUE(::Bot::FlierFlight::OrbThrowPlace(1275, 1360, first, [](s32, s32) { return true; }, x, y, left));
        EXPECT_EQ(x > 1275, left);
        EXPECT_TRUE(::Bot::FlierFlight::GrenadeMeets(x, y, left, 25, 1275, 1360, 8));
        EXPECT_FALSE(::Bot::FlierFlight::OrbThrowPlace(1275, 1360, first, [](s32, s32) { return false; }, x, y, left));
    }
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
