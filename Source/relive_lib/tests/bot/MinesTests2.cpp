#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Actions/Mudokons/Table.hpp"
#include "../../Bot/ZCrossing.hpp"
#include "../../Bot/Facts/Throws.hpp"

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

TEST(BotMines, AMineASwitchSetsGoingIsWhereItsTrackAndPaceTakeIt)
{
    BombCycle cycle;
    cycle.SetTracks(5, BombCycle::Tracks(LassoTrack()));
    cycle.Observe(1, 5, {});
    cycle.SetSwitch(35, false);
    EXPECT_EQ(cycle.Sleepers(), (std::vector<s32>{35}));
    // Where it waits, as it is set going
    EXPECT_TRUE(cycle.WokenHits(35, false, 0, BombCycle::Box{1010, 80, 1018, 95}));
    EXPECT_FALSE(cycle.WokenHits(35, false, 0, BombCycle::Box{1040, 80, 1050, 95}));
    EXPECT_FALSE(cycle.WokenHits(35, true, 0, BombCycle::Box{1010, 80, 1018, 95}));
    // 30 frames on: up to 8 a frame in the first 8 (50 in all), then 8 a frame: 226 on from 1014, round the corner
    // at 1200 and 40 along the top of the round
    EXPECT_TRUE(cycle.WokenHits(35, false, 30, BombCycle::Box{1236, 80, 1244, 95}));
    EXPECT_FALSE(cycle.WokenHits(35, false, 30, BombCycle::Box{1150, 80, 1160, 95}));
    // Going round for good: 400 round, 50 frames a lap at 8, from frame 30 on
    EXPECT_TRUE(cycle.WokenHits(35, false, 80, BombCycle::Box{1236, 80, 1244, 95}));
    // On: none waits
    cycle.SetSwitch(35, true);
    EXPECT_TRUE(cycle.Sleepers().empty());
}

TEST(BotMines, AMineOnTheLeadOfARoundIsKnownFromTheMapAtItsPace)
{
    BombCycle cycle;
    cycle.SetTracks(5, BombCycle::Tracks(LassoTrack()));
    const auto seen = [](s32 x, s32 y)
    {
        BombCycle::Seen s;
        s.mId = 7;
        s.mX = x * 256;
        s.mY = y * 256;
        s.mLeft = -11;
        s.mTop = -26;
        s.mRight = 13;
        s.mBottom = -2;
        return s;
    };
    // Along its lead at 8 a frame: known once its pace is, without a lap watched
    u32 frame = 1;
    for (s32 k = 0; k < 12; k++)
    {
        cycle.Observe(frame++, 5, {seen(1020 + 8 * k, 100)}, true);
    }
    ASSERT_TRUE(cycle.Known(7));
    EXPECT_EQ(cycle.Lap256(7), 50 * 256);
    // At 1108 now: into the round at 1200 in 11 or 12 frames, then along its top
    BombCycle::Box box;
    ASSERT_TRUE(cycle.At(7, 5, box));
    EXPECT_NEAR((box.mX1 + box.mX2) / 2, 1108 + 40 + 1, 3);
    ASSERT_TRUE(cycle.At(7, 20, box));
    EXPECT_NEAR((box.mX1 + box.mX2) / 2, 1108 + 160 + 1, 3);
    EXPECT_NEAR((box.mY1 + box.mY2) / 2, 100 - 14, 3);
    // and down its right side, never back along the lead
    ASSERT_TRUE(cycle.At(7, 30, box));
    EXPECT_NEAR((box.mX1 + box.mX2) / 2, 1300 + 1, 3);
    for (s32 f = 30; f < 400; f++)
    {
        EXPECT_FALSE(cycle.Hits(false, f, BombCycle::Box{1000, 80, 1150, 95})) << f;
    }
}

TEST(BotMines, WhereAMineCanEverBeIsItsTrackOnTheMap)
{
    NavInput in = BoxTrack();
    // (a floor line through it is no track; a mine by no track stays where it is put; one on a track that does
    // not come round has all of it both ways)
    in.mLines.push_back(Line(3800, 335, 4100, 335, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eFlyingMine, 3000, 100, 3025, 120));
    in.mLines.push_back(Line(2000, 100, 2100, 100, 8));
    in.mLines.push_back(Line(2100, 100, 2100, 200, 8));
    in.mLines.push_back(Line(2100, 200, 2200, 200, 8));
    in.mFeatures.push_back(Feature(FeatureKind::eFlyingMine, 2090, 140, 2110, 160));
    NavFeature small = Feature(FeatureKind::eFlyingMine, 3925, 330, 3950, 350);
    small.mHalf = true;
    in.mFeatures.push_back(small);
    const std::vector<BombCycle::Track> tracks = BombCycle::Tracks(in);
    ASSERT_EQ(tracks.size(), 4u);
    EXPECT_EQ(tracks[0].mXs, (std::vector<s32>{3875, 4000, 4000, 3875, 3875}));
    EXPECT_EQ(tracks[0].mYs, (std::vector<s32>{340, 340, 460, 460, 340}));
    EXPECT_FALSE(tracks[0].mHalf);
    EXPECT_EQ(tracks[1].mXs, (std::vector<s32>{3000}));
    EXPECT_EQ(tracks[1].mYs, (std::vector<s32>{100}));
    EXPECT_EQ(tracks[2].mXs, (std::vector<s32>{2000, 2100, 2100, 2200}));
    EXPECT_EQ(tracks[2].mYs, (std::vector<s32>{100, 100, 200, 200}));
    EXPECT_TRUE(tracks[3].mHalf);

    BombCycle cycle;
    EXPECT_FALSE(cycle.Any());
    cycle.SetTracks(5, tracks);
    EXPECT_TRUE(cycle.HasTracks(5));
    cycle.Observe(1, 5, {});
    EXPECT_TRUE(cycle.Any());
    // Its box is from 11 left of where it is to 13 right, and from 26 to 4 above: a place just clear of that on
    // each side is never met, one a pixel nearer is
    const auto ever = [&cycle](s32 x1, s32 y1, s32 x2, s32 y2)
    {
        return cycle.Ever(false, BombCycle::Box{x1, y1, x2, y2});
    };
    EXPECT_TRUE(ever(3930, 300, 3950, 320));
    EXPECT_FALSE(ever(3930, 337, 3950, 420));
    EXPECT_TRUE(ever(3930, 336, 3950, 420));
    EXPECT_FALSE(ever(3930, 300, 3950, 313));
    EXPECT_TRUE(ever(3930, 300, 3950, 314));
    EXPECT_FALSE(ever(4014, 380, 4030, 400));
    EXPECT_TRUE(ever(4013, 380, 4030, 400));
    EXPECT_FALSE(ever(3840, 380, 3863, 400));
    EXPECT_TRUE(ever(3840, 380, 3864, 400));
    // (the one that stays put, and the track that does not come round)
    EXPECT_TRUE(ever(2990, 80, 3010, 90));
    EXPECT_TRUE(ever(2150, 180, 2160, 190));
    EXPECT_FALSE(ever(2150, 80, 2160, 90));
    // Half the size at the other scale
    EXPECT_TRUE(cycle.Ever(true, BombCycle::Box{4005, 380, 4030, 400}));
    EXPECT_FALSE(cycle.Ever(true, BombCycle::Box{4007, 380, 4030, 400}));
    // No mine on it yet: its screen has not loaded
    const BombCycle::Box onTop{3930, 300, 3950, 345};
    EXPECT_TRUE(cycle.Missing(false, onTop));
    EXPECT_FALSE(cycle.Watching(false, onTop));
    EXPECT_FALSE(cycle.Missing(false, BombCycle::Box{3930, 380, 3950, 420}));
    // One there, and watched: not known until it has been round
    TestMine mine = BoxMine();
    u32 frame = 1;
    for (s32 i = 0; i < 30; i++)
    {
        mine.Step();
        cycle.Observe(++frame, 5, {mine.Seen(7)});
    }
    EXPECT_FALSE(cycle.Missing(false, onTop));
    EXPECT_TRUE(cycle.Watching(false, onTop));
    EXPECT_FALSE(cycle.Watching(false, BombCycle::Box{3930, 380, 3950, 420}));
    EXPECT_FALSE(cycle.Watching(true, onTop));
    for (s32 i = 0; i < 100; i++)
    {
        mine.Step();
        cycle.Observe(++frame, 5, {mine.Seen(7)});
    }
    EXPECT_FALSE(cycle.Missing(false, onTop));
    EXPECT_FALSE(cycle.Watching(false, onTop));
    EXPECT_TRUE(ever(3930, 300, 3950, 320));
    // Out of sight again (its lap is kept): none on the track
    cycle.Observe(++frame, 5, {});
    EXPECT_TRUE(cycle.Missing(false, onTop));
    EXPECT_FALSE(cycle.Watching(false, onTop));
    EXPECT_TRUE(ever(3930, 300, 3950, 320));
    // The tracks are another path's: nothing of them here
    cycle.Observe(++frame, 6, {});
    EXPECT_FALSE(cycle.Any());
    EXPECT_FALSE(cycle.Ever(false, onTop));
    EXPECT_FALSE(cycle.Missing(false, onTop));
}

TEST(BotMines, DISABLED_WhereHeIsFrameByFrameOfAHopAndAFallIsAsMeasured)
{
    // A hop over a gap: 10 frames where he stands (leaning back, then far forward), 5 through the air, 9 landing
    {
        NavInput in;
        in.mLines.push_back(Line(0, 100, 200, 100, 0));
        in.mLines.push_back(Line(250, 100, 400, 100, 0));
        NavGraph g;
        g.Build(in);
        const NavEdge* hop = FindEdge(g, g.NodeAt(187, 100, false), g.NodeAt(262, 100, false), EdgeKind::eHop);
        ASSERT_NE(hop, nullptr);
        const std::vector<GoToTask::Body> at = BodiesOf(g, hop, false);
        ASSERT_EQ(at.size(), 24u);
        for (std::size_t i = 0; i < 24; i++)
        {
            EXPECT_EQ(at[i].mX, i < 10 ? 187 : i < 15 ? 187 + 15 * (static_cast<s32>(i) - 9) : 262) << i;
            EXPECT_EQ(at[i].mY, 100) << i;
        }
        // (his box: 23 behind and 19 ahead at first, 45 ahead as he goes off, trailing in the air, 26 landing)
        const BombCycle::Box lean = GoToTask::BombBody(at[0]);
        EXPECT_EQ(lean.mX1, 187 - 23);
        EXPECT_EQ(lean.mX2, 187 + 19);
        EXPECT_EQ(lean.mY1, 100 - 55 - 1);
        EXPECT_EQ(lean.mY2, 99);
        const BombCycle::Box off = GoToTask::BombBody(at[9]);
        EXPECT_EQ(off.mX1, 187 - 14);
        EXPECT_EQ(off.mX2, 187 + 45);
        const BombCycle::Box air = GoToTask::BombBody(at[14]);
        EXPECT_EQ(air.mX1, 262 - 44);
        EXPECT_EQ(air.mX2, 262 + 9);
        const BombCycle::Box land = GoToTask::BombBody(at[20]);
        EXPECT_EQ(land.mX1, 262 - 26);
        EXPECT_EQ(land.mX2, 262 + 26);
        // And a moment standing where it ends: 14 to either side and 53 high
        const std::vector<GoToTask::Body> rested = BodiesOf(g, hop, true);
        ASSERT_EQ(rested.size(), 36u);
        const BombCycle::Box stood = GoToTask::BombBody(rested[30]);
        EXPECT_EQ(stood.mX1, 262 - 14);
        EXPECT_EQ(stood.mX2, 262 + 14);
        EXPECT_EQ(stood.mY1, 100 - 53 - 1);
        // The other way his box is the other way round
        const NavEdge* back = FindEdge(g, g.NodeAt(262, 100, false), g.NodeAt(187, 100, false), EdgeKind::eHop);
        ASSERT_NE(back, nullptr);
        const BombCycle::Box backOff = GoToTask::BombBody(BodiesOf(g, back, false)[9]);
        EXPECT_EQ(backOff.mX1, 262 - 45);
        EXPECT_EQ(backOff.mX2, 262 + 14);
    }
    // A hop down 100 (the Barracks' path 5, off 4337,340 to the left): level for those 5, then down faster and
    // faster for 6, a cell further out
    {
        NavInput in;
        in.mLines.push_back(Line(4325, 340, 4525, 340, 0));
        in.mLines.push_back(Line(4025, 440, 4250, 440, 0));
        NavGraph g;
        g.Build(in);
        const NavEdge* hop = FindEdge(g, g.NodeAt(4337, 340, false), g.NodeAt(4237, 440, false), EdgeKind::eHop);
        ASSERT_NE(hop, nullptr) << g.Text();
        const std::vector<GoToTask::Body> at = BodiesOf(g, hop, false);
        ASSERT_EQ(at.size(), 30u);
        EXPECT_EQ(at[9].mX, 4337);
        EXPECT_EQ(at[14].mX, 4262);
        EXPECT_EQ(at[14].mY, 340);
        EXPECT_EQ(at[15].mY, 345);
        EXPECT_EQ(at[17].mY, 340 + (90 + 207) / 10);
        EXPECT_LT(at[17].mX, 4262);
        EXPECT_GT(at[17].mX, 4237);
        EXPECT_EQ(at[20].mX, 4237);
        EXPECT_EQ(at[20].mY, 440);
        EXPECT_EQ(at[29].mY, 440);
    }
    // Walked off an edge: 6 frames on the floor, down 0.9 t squared, 10 on his feet again
    {
        NavInput in;
        in.mLines.push_back(Line(0, 100, 200, 100, 0));
        in.mLines.push_back(Line(0, 200, 400, 200, 0));
        NavGraph g;
        g.Build(in);
        const NavEdge* fall = FindEdge(g, g.NodeAt(187, 100, false), g.NodeAt(212, 200, false), EdgeKind::eFall);
        ASSERT_NE(fall, nullptr) << g.Text();
        const std::vector<GoToTask::Body> at = BodiesOf(g, fall, false);
        ASSERT_EQ(at.size(), 27u);
        EXPECT_EQ(at[5].mY, 100);
        EXPECT_EQ(at[5].mX, 199);
        EXPECT_EQ(at[10].mX, 212);
        EXPECT_EQ(at[11].mY, 100 + 9 * 25 / 10);
        EXPECT_EQ(at[16].mY, 190);
        EXPECT_EQ(at[17].mY, 200);
        EXPECT_EQ(at[26].mY, 200);
        // (wider and higher in the air)
        EXPECT_EQ(GoToTask::BombBody(at[11]).mX1, at[11].mX - 35);
        EXPECT_EQ(GoToTask::BombBody(at[11]).mY1, at[11].mY - 64 - 1);
        EXPECT_EQ(GoToTask::BombBody(at[20]).mX1, 212 - 26);
    }
    // A hop up to a ledge: off as any hop, 3 level and 6 up to it, 3 hung under it on the side he came from, then
    // 23 pulling himself up, his box over the ledge long before he stands on it
    {
        NavInput in;
        in.mLines.push_back(Line(475, 960, 575, 960, 0));
        in.mLines.push_back(Line(300, 880, 450, 880, 0));
        NavFeature edge = Feature(FeatureKind::eEdge, 425, 880, 449, 904);
        edge.mA = 1;
        edge.mDir = 0;
        in.mFeatures.push_back(edge);
        NavGraph g;
        g.Build(in);
        const NavEdge* hop = FindEdge(g, g.NodeAt(487, 960, false), g.NodeAt(437, 880, false), EdgeKind::eHop);
        ASSERT_NE(hop, nullptr) << g.Text();
        const std::vector<GoToTask::Body> at = BodiesOf(g, hop, false);
        ASSERT_EQ(at.size(), 45u);
        EXPECT_EQ(at[9].mX, 487);
        EXPECT_EQ(at[12].mX, 487 - 19);
        EXPECT_EQ(at[12].mY, 960);
        EXPECT_EQ(at[18].mX, 448);
        EXPECT_EQ(at[18].mY, 889);
        const BombCycle::Box hung = GoToTask::BombBody(at[20]);
        EXPECT_EQ(hung.mX1, 437 - 6);
        EXPECT_EQ(hung.mX2, 437 + 27);
        EXPECT_EQ(hung.mY1, 880 + 4);
        EXPECT_EQ(hung.mY2, 880 + 64);
        const BombCycle::Box pulling = GoToTask::BombBody(at[30]);
        EXPECT_EQ(pulling.mY1, 880 - 37);
        EXPECT_EQ(pulling.mY2, 880 + 33);
        const BombCycle::Box up = GoToTask::BombBody(at[44]);
        EXPECT_EQ(up.mY1, 880 - 54);
        EXPECT_EQ(up.mY2, 880 + 10);
    }
}

TEST(BotMines, TheWayIsGoneFromOnePlaceNoMineReachesToTheNextWhenAllOfItFitsInBetween)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    NavGraph g;
    g.Build(in);
    TestMine mine = ShaftMine(79);
    u32 frame = 0;
    BombCycle cycle = Watched(mine, frame);
    ASSERT_TRUE(cycle.Known(7));
    // The two cells it comes down through are no place to wait, standing or crouched; the ones either side are
    bool duck = true;
    EXPECT_TRUE(GoToTask::BombStop(g, cycle, g.NodeAt(362, 100, false), duck));
    EXPECT_FALSE(duck);
    EXPECT_FALSE(GoToTask::BombStop(g, cycle, g.NodeAt(387, 100, false), duck));
    EXPECT_FALSE(GoToTask::BombStop(g, cycle, g.NodeAt(412, 100, false), duck));
    EXPECT_TRUE(GoToTask::BombStop(g, cycle, g.NodeAt(437, 100, false), duck));
    EXPECT_FALSE(duck);
    // One that stops 15 higher goes over a crouched man
    {
        TestMine high = ShaftMine(64);
        u32 f = 0;
        const BombCycle over = Watched(high, f);
        EXPECT_TRUE(GoToTask::BombStop(g, over, g.NodeAt(387, 100, false), duck));
        EXPECT_TRUE(duck);
        EXPECT_TRUE(GoToTask::BombStop(g, over, g.NodeAt(362, 100, false), duck));
        EXPECT_FALSE(duck);
        // (and one rolled under: any time)
        std::vector<s32> under;
        ASSERT_TRUE(g.FindPath(g.NodeAt(362, 100, false), g.NodeAt(437, 100, false), nullptr, under));
        for (s32 later = 0; later < 90; later++)
        {
            EXPECT_TRUE(GoToTask::BombsClear(g, over, under, under.size(), true, 0, later)) << later;
        }
        // (from a crouch under it, the frames before the roll are as crouched as the roll: not the standing 56 of one who gets up and goes. Stock Yards 6's
        // walkway, rolled on from 4511 under the flying mines' round; stood for the two frames before, a pixel into it.)
        std::vector<s32> from;
        ASSERT_TRUE(g.FindPath(g.NodeAt(387, 100, false), g.NodeAt(412, 100, false), nullptr, from));
        bool better = false;
        for (s32 later = 0; later < 90; later++)
        {
            const bool stood = GoToTask::BombsClear(g, over, from, from.size(), true, 0, later);
            const bool crouched = GoToTask::BombsClear(g, over, from, from.size(), true, 0, later, false, -1, 0, true);
            EXPECT_TRUE(crouched || !stood) << later;
            better = better || (crouched && !stood);
        }
        EXPECT_TRUE(better);
    }

    // Through: three cells at a walk and a moment at the end, 47 frames in which it has to be up out of the way
    std::vector<s32> path;
    ASSERT_TRUE(g.FindPath(g.NodeAt(362, 100, false), g.NodeAt(437, 100, false), nullptr, path));
    ASSERT_EQ(path.size(), 3u);
    std::vector<GoToTask::Body> bodies;
    GoToTask::Bodies(g, path, 0, path.size(), false, true, bodies);
    ASSERT_EQ(bodies.size(), 47u);
    // (and the two frames it takes him to start on it, standing where he is)
    {
        GoToTask::Body standing;
        standing.mX = 362;
        standing.mY = 100;
        bodies.insert(bodies.begin(), 2, standing);
    }
    s32 clear = 0;
    s32 firstClear = -1;
    for (s32 later = 0; later < 85; later++)
    {
        const bool now = GoToTask::BombsClear(g, cycle, path, path.size(), false, 0, later);
        clear += now ? 1 : 0;
        firstClear = now && firstClear < 0 ? later : firstClear;
        // What it says is so: the mine as it then goes meets him on no frame of the way, or does on one
        TestMine then = mine;
        for (s32 i = 0; i < later; i++)
        {
            then.Step();
        }
        // (or he a frame later than that)
        bool met = false;
        bool metLate = false;
        for (const GoToTask::Body& body : bodies)
        {
            const BombCycle::Seen seen = then.Seen(7);
            const BombCycle::Box real{seen.mX / 256 + seen.mLeft, seen.mY / 256 + seen.mTop, seen.mX / 256 + seen.mRight, seen.mY / 256 + seen.mBottom};
            met = met || real.Meets(GoToTask::BombBody(body));
            then.Step();
            const BombCycle::Seen next = then.Seen(7);
            const BombCycle::Box after{next.mX / 256 + next.mLeft, next.mY / 256 + next.mTop, next.mX / 256 + next.mRight, next.mY / 256 + next.mBottom};
            metLate = metLate || after.Meets(GoToTask::BombBody(body));
        }
        if (now)
        {
            EXPECT_FALSE(met) << later;
            EXPECT_FALSE(metLate) << later;
        }
        else
        {
            EXPECT_TRUE(met || metLate) << later;
        }
    }
    // (a lap is 85 frames; it is low enough to meet him for some 20 of them, and he is in its way for some 30
    // of his 47)
    EXPECT_GT(clear, 15);
    EXPECT_LT(clear, 45);
    ASSERT_GE(firstClear, 0);
    // Standing where he is first, it is as if it were that much later
    for (s32 later = 0; later < 60; later += 3)
    {
        EXPECT_EQ(GoToTask::BombsClear(g, cycle, path, path.size(), false, 20, later), GoToTask::BombsClear(g, cycle, path, path.size(), false, 0, later + 20)) << later;
    }
    // And what it says of later is what it says then
    for (s32 later = 1; later <= 40; later++)
    {
        const bool said = GoToTask::BombsClear(g, cycle, path, path.size(), false, 0, later);
        BombCycle then = cycle;
        TestMine moved = mine;
        for (s32 i = 0; i < later; i++)
        {
            moved.Step();
            then.Observe(frame + 1 + static_cast<u32>(i), 5, {moved.Seen(7)});
        }
        if (then.Known(7))
        {
            EXPECT_EQ(GoToTask::BombsClear(g, then, path, path.size(), false, 0, 0), said) << later;
        }
    }
    // Only the first cell of it: the mine is no matter there
    EXPECT_TRUE(GoToTask::BombsClear(g, cycle, std::vector<s32>{}, 0, false, 0, 0));
}

TEST(BotMines, DISABLED_WhereHeIsFrameByFrameOfARunningJumpThatEndsHungFromALedgeIsAsMeasured)
{
    // The Barracks' path 5, off 2012,1660 to the ledge at 2137,1660 with a flying mine going round under it: run to
    // where he takes off, 16 frames through the air (up to 31 over where he left, 15 under it as he catches the
    // ledge), then hung under the ledge and up over it in 26
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(200, 100, 300, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 200, 100, 224, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const NavEdge* jump = FindEdge(g, g.NodeAt(12, 100, false), g.NodeAt(212, 100, false), EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr) << g.Text();
    ASSERT_EQ(jump->mX, 87);
    const std::vector<GoToTask::Body> bodies = BodiesOf(g, jump, false);
    // (the run to the take-off, 75 at 6.25 a frame, then 16 and 26)
    const std::size_t run = 12;
    ASSERT_EQ(bodies.size(), run + 16 + 26);
    EXPECT_EQ(bodies[0].mX, 12);
    EXPECT_EQ(bodies[6].mX, 49);
    EXPECT_EQ(bodies[0].mY, 100);
    EXPECT_EQ(bodies[0].mDown, 0);
    // In the air: up to 31 over the floor in the middle of it, under it at the end, his box 69 high
    EXPECT_EQ(bodies[run].mY, 100);
    EXPECT_EQ(bodies[run + 8].mY, 69);
    EXPECT_EQ(bodies[run + 15].mY, 115);
    EXPECT_EQ(bodies[run + 8].mUp, 69);
    EXPECT_GT(bodies[run + 8].mX, 87);
    EXPECT_LT(bodies[run + 8].mX, 201);
    EXPECT_EQ(bodies[run + 15].mX, 201);
    // Hung: at the ledge, his box from 5 under it to 65 under it, then up
    EXPECT_EQ(bodies[run + 16].mX, 212);
    EXPECT_EQ(bodies[run + 16].mY, 100);
    EXPECT_EQ(bodies[run + 16].mUp, -5);
    EXPECT_EQ(bodies[run + 16].mDown, 65);
    EXPECT_EQ(bodies[run + 16 + 3].mDown, 70);
    EXPECT_EQ(bodies[run + 16 + 7].mDown, 34);
    EXPECT_EQ(bodies[run + 16 + 7].mUp, 36);
    EXPECT_EQ(bodies[run + 16 + 19].mDown, 11);
    EXPECT_EQ(bodies[run + 16 + 25].mUp, 53);
}

TEST(BotMines, DISABLED_WhereHeIsFrameByFrameOfARideOnALiftIsAsMeasured)
{
    // The Barracks' path 5, the lift at 1362 from 1260 up: 7 frames until it moves, then 4 a frame
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 176, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    NavGraph g;
    g.Build(in);
    const NavEdge* up = FindEdge(g, g.NodeAt(137, 300, false), g.NodeAt(137, 100, false), EdgeKind::eLift);
    ASSERT_NE(up, nullptr);
    const std::vector<GoToTask::Body> bodies = BodiesOf(g, up, false);
    ASSERT_EQ(bodies.size(), 7u + 50u);
    EXPECT_EQ(bodies[0].mY, 300);
    EXPECT_EQ(bodies[6].mY, 300);
    EXPECT_EQ(bodies[7].mY, 300);
    EXPECT_EQ(bodies[8].mY, 296);
    EXPECT_EQ(bodies[32].mY, 200);
    EXPECT_EQ(bodies[56].mY, 104);
    for (const GoToTask::Body& b : bodies)
    {
        EXPECT_EQ(b.mX, 137);
        EXPECT_EQ(b.mBack, 23);
        EXPECT_EQ(b.mFront, 23);
        EXPECT_EQ(b.mUp, 55);
    }
    // (and down)
    const NavEdge* down = FindEdge(g, g.NodeAt(137, 100, false), g.NodeAt(137, 300, false), EdgeKind::eLift);
    ASSERT_NE(down, nullptr);
    const std::vector<GoToTask::Body> lower = BodiesOf(g, down, false);
    ASSERT_EQ(lower.size(), 57u);
    EXPECT_EQ(lower[6].mY, 100);
    EXPECT_EQ(lower[32].mY, 200);
}

TEST(BotUse, WhatAClockSetsIsOwedUntilItHasFollowedItsInput)
{
    World world;
    Entity clock = MakeEntity(EntityKind::eSwitchLogic, 9, 0, 0, 24, 24);
    clock.mHoldOnly = true;
    clock.mInputs[0] = 132;
    clock.mInputs[5] = 300;
    clock.mSwitch = 142;
    world.mEntities.push_back(clock);
    // The wheel not turned yet: nothing owed
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 0);
    world.mSwitches[132] = 1;
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 300);
    // (another switch's clock is none of this one's)
    EXPECT_EQ(UseTask::ClockOwed(world, 133, 1), 0);
    // It has followed
    world.mSwitches[142] = 1;
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 0);
    // (one with no delay is not waited for, nor a switch made of others that is no clock)
    world.mSwitches[142] = 0;
    world.mEntities[0].mInputs[5] = 0;
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 0);
    world.mEntities[0].mInputs[5] = 300;
    world.mEntities[0].mHoldOnly = false;
    EXPECT_EQ(UseTask::ClockOwed(world, 132, 1), 0);
}

TEST(BotSweep, AHoistIsGoneUpOnlyWhenNoDrillIsInTheWayForAsLongAsItTakes)
{
    // A drill that goes along 300..500 at 70..90 (it is at 500 less its offset, 13 either side), at 3 a frame;
    // a hoist at 480 from the floor at 200 to the ledge at 100: he goes through 40..200 there
    World world;
    // Parked at the left end and off to the right at once: at the hoist within 56 frames
    world.mSweeps.push_back(DrillAt(200, 0));
    EXPECT_TRUE(GoToTask::PastDrills(world, 480, 200, 100, false, false));
    // (not at a hoist it does not come to)
    EXPECT_FALSE(GoToTask::PastDrills(world, 250, 200, 100, false, false));
    // (nor one under a ledge it is well over: he goes through 240..400)
    EXPECT_FALSE(GoToTask::PastDrills(world, 480, 400, 300, false, false));
    // At the hoist now: no
    world.mSweeps[0] = DrillAt(20, 2);
    EXPECT_TRUE(GoToTask::PastDrills(world, 480, 200, 100, false, false));
    // (a drill at the other scale is not his)
    world.mSweeps[0].mHalf = true;
    EXPECT_FALSE(GoToTask::PastDrills(world, 480, 200, 100, false, false));
    // No drill to be seen: gone up, unless he is under one the map has
    world.mSweeps.clear();
    EXPECT_FALSE(GoToTask::PastDrills(world, 480, 200, 100, false, false));
    EXPECT_TRUE(GoToTask::PastDrills(world, 480, 200, 100, false, true));
}

TEST(BotSweep, ADrillThatStandsStillAsItsSwitchIsIsKnownOfWhereItReaches)
{
    World world;
    Entity drill = MakeEntity(EntityKind::eDrill, 9, 2525, 17, 2549, 80);
    drill.mSwitch = 201;
    // (one that runs while its switch is on, and starts off)
    drill.mInputs[0] = 1;
    drill.mInputs[1] = 0;
    world.mEntities.push_back(drill);
    // Off: it stands, and the cells under it are ones to go a step at a time
    EXPECT_TRUE(GoToTask::DormantDrillOver(world, 2537, 100, false));
    EXPECT_TRUE(GoToTask::DormantDrillOver(world, 2512, 100, false));
    EXPECT_FALSE(GoToTask::DormantDrillOver(world, 2487, 100, false));
    // (not one over a floor well under it)
    EXPECT_FALSE(GoToTask::DormantDrillOver(world, 2537, 200, false));
    // Set going: it is a drill at work, which is timed, and no longer this
    world.mSwitches[201] = 1;
    EXPECT_FALSE(GoToTask::DormantDrillOver(world, 2537, 100, false));
    // (one no switch turns is never this)
    world.mSwitches[201] = 0;
    world.mEntities[0].mInputs[0] = 0;
    EXPECT_FALSE(GoToTask::DormantDrillOver(world, 2537, 100, false));
}

// AO, a ring Mudokon under a moving bomb: its code is begun only once the time the mine leaves him has been enough for all
// of it a few times running. Scrabania's path 9 on seed 2: 63 frames, 199 for one frame as the mine was seen to stop, then
// 66; begun on the 199, the mine had him six times over and the run was STUCK in path 7, aosa/br2.
TEST(BotMines, ARingMudokonsCodeIsNotBegunOnOneFramesTimeFromTheMine)
{
    const s32 need = 4 * 19 + 60;
    s32 run = 0;
    EXPECT_FALSE(GoToTask::IsClearSteadily(run, 63, need));
    EXPECT_FALSE(GoToTask::IsClearSteadily(run, 199, need));
    EXPECT_FALSE(GoToTask::IsClearSteadily(run, 66, need));
    EXPECT_FALSE(GoToTask::IsClearSteadily(run, 47, need));
    // (steady: begun on the third)
    EXPECT_FALSE(GoToTask::IsClearSteadily(run, 250, need));
    EXPECT_FALSE(GoToTask::IsClearSteadily(run, 249, need));
    EXPECT_TRUE(GoToTask::IsClearSteadily(run, 248, need));
    EXPECT_TRUE(GoToTask::IsClearSteadily(run, 247, need));
    // (one short: from the start again)
    EXPECT_FALSE(GoToTask::IsClearSteadily(run, need, need));
    EXPECT_FALSE(GoToTask::IsClearSteadily(run, 300, need));
}

// AO, a ring Mudokon on a floor a moving bomb goes over (Scrabania's path 9): once it listens it waits for the code as long as
// it takes, but between two words of it it hears for 60 frames only. The code is begun only where the mine leaves time for
// all of it and for getting out of the way after, and once begun it is said through. Saves are not taken there with the
// mine about to come.
TEST(BotMines, ARingMudokonsCodeIsBegunOnlyWhereTheMineLeavesTimeForAllOfIt)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(280, 460, 300, 460, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 290, 460);
    const s32 at = NodeNear(bot.Nav(), 290, 460);
    ASSERT_GE(at, 0);
    BotTestAccess::Put(bot, bot.Nav().Nodes()[at].mX, bot.Nav().Nodes()[at].mY);
    World& world = BotTestAccess::TheWorld(bot);
    Entity mud;
    mud.mKind = EntityKind::eRingMud;
    mud.mId = 4009;
    mud.mX1 = 300;
    mud.mX2 = 310;
    mud.mY2 = 460;
    world.mEntities.push_back(mud);
    World::ListenerAt listener;
    listener.mX = 305;
    listener.mY = 460;
    // (it faces left, at him: he faces right, at it)
    listener.mFacingLeft = true;
    listener.mListens = true;
    listener.mSay = {0x100, 0x200, 0x400};
    world.mListeners.push_back(listener);
    // A mine round a box 280 wide and 200 high whose foot is his floor: some 140 frames a lap, over him for some 8 of them
    TestMine mine;
    mine.mXs = {150, 430, 430, 150, 150};
    mine.mYs = {460, 460, 260, 260, 460};
    BombCycle& bombs = BotTestAccess::Bombs(bot);
    u32 frame = 0;
    const auto step = [&]()
    {
        mine.Step();
        bombs.Observe(++frame, 0, {mine.Seen(7)});
    };
    for (s32 i = 0; i < 400; i++)
    {
        step();
    }
    ASSERT_TRUE(bombs.Known(7));
    const BombCycle& cycle = bombs;
    const auto clear = [&]()
    {
        return GoToTask::MinesClearFor(bot.Nav(), cycle, at, 0, 300);
    };
    // Three words: 57 frames of them and 60 over
    const s32 need = 3 * 19 + 60;
    const auto word = [](const TaskStep& s) -> u32
    {
        return s.mKind == TaskStep::Kind::ePrim && s.mPrim.mKind == Prim::Kind::eWait ? s.mPrim.mBits : 0u;
    };
    ActionTask task(MakeRingMud(4009, at));
    // Not begun while the mine is to come within that, though it leaves time for a word or two (before, a word at a time)
    // (from just after it has gone by: the time it leaves him then, down to the next time it comes)
    for (s32 i = 0; i < 300 && !(clear() > need); i++)
    {
        step();
    }
    for (s32 i = 0; i < 300 && clear() > need; i++)
    {
        step();
    }
    ASSERT_LE(clear(), need);
    s32 tried = 0;
    s32 savesNear = 0;
    for (s32 i = 0; i < 300 && !(clear() > need); i++)
    {
        if (clear() > 50)
        {
            EXPECT_EQ(word(task.Next(bot, "")), 0u) << clear();
            tried++;
        }
        savesNear += clear() <= ::Bot::Bot::kMineSaveClear && BotTestAccess::MineNearSave(bot) ? 1 : 0;
        step();
    }
    EXPECT_GT(tried, 20);
    EXPECT_GT(savesNear, 0);
    // Begun once it leaves the time for all of it, and said through, a word each 19 frames, whatever the mine
    ASSERT_GT(clear(), need);
    EXPECT_FALSE(BotTestAccess::MineNearSave(bot));
    // (and only once that time has held a few calls running: GoToTask::IsClearSteadily)
    for (s32 i = 1; i < GoToTask::kSteadyCalls; i++)
    {
        EXPECT_EQ(word(task.Next(bot, "")), 0u);
        step();
        ASSERT_GT(clear(), need);
    }
    EXPECT_EQ(word(task.Next(bot, "")), 0x100u);
    for (s32 i = 0; i < 19; i++)
    {
        step();
    }
    EXPECT_EQ(word(task.Next(bot, "")), 0x200u);
    for (s32 i = 0; i < 19; i++)
    {
        step();
    }
    EXPECT_EQ(word(task.Next(bot, "")), 0x400u);
    // It gave up on that and wants his hello again (given, as 60 of his waits have gone by): the code from the start once it
    // listens again, timed afresh. (Before, what he had said was taken for said, and the code never given again.)
    task.Next(bot, "");
    world.mListeners[0].mListens = false;
    world.mListeners[0].mWantsHello = true;
    task.Next(bot, "");
    world.mListeners[0].mWantsHello = false;
    world.mListeners[0].mListens = true;
    for (s32 i = 0; i < 300 && !(clear() > need); i++)
    {
        step();
    }
    ASSERT_GT(clear(), need);
    for (s32 i = 1; i < GoToTask::kSteadyCalls; i++)
    {
        EXPECT_EQ(word(task.Next(bot, "")), 0u);
        step();
        ASSERT_GT(clear(), need);
    }
    EXPECT_EQ(word(task.Next(bot, "")), 0x100u);
}

// AO: a mine a switch has set going, not yet seen round its track: it may be anywhere on the track, and the track is its line, not the box about it. A box
// inside the round that its line doesn't come near is clear. Stock Yards 6's walkway, #4360: the rolled Abe's top was 1 px into the box about its track.
TEST(BotMines, AMineASwitchHasSetGoingMayBeAnywhereOnItsTrackNotInTheBoxAboutIt)
{
    BombCycle cycle;
    cycle.SetTracks(5, BombCycle::Tracks(LassoTrack()));
    BombCycle::Seen s;
    s.mId = 7;
    s.mX = 1020 * 256;
    s.mY = 100 * 256;
    s.mLeft = -11;
    s.mTop = -26;
    s.mRight = 13;
    s.mBottom = -2;
    cycle.Observe(1, 5, {s}, true);
    cycle.SetSwitch(35, true);
    EXPECT_TRUE(cycle.Hits(false, 50, BombCycle::Box{1295, 140, 1305, 160}));
    EXPECT_FALSE(cycle.Hits(false, 50, BombCycle::Box{1240, 140, 1250, 160}));
}

// AO, saving them, Rupture Farms' path 15, Secret Area A: the way from 1339 goes a cell under the fast saw of 1347..1373 to 1364 and
// hops on from there over the gap, by the saw of 1447..1473, never both out of the way at once. The roll goes on along the floor
// out from under the first (GoToTask::RollOutPast) to 1389 and stops; the rest is timed from there on its own.
TEST(BotSweep, AoARollUnderOneDrillAloneWhenTheWayOnByTheNextNeverClears)
{
    NavInput in;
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

// AO, saving them: a lever pulled from under a meat saw that comes down within the pull is stepped away from first
// (UseTask::SweptUseCell). RuptureFarms' path 15, Secret A: the lever of 1489 pulled from 1464 under the saw of 1447..1473.
TEST(BotUse, AnAoLeverCellASawComesDownOnWithinThePullIsSwept)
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

// AE, the Mudomo vault's path 15, Secret 17: no checkpoint while he crouches in a corner under a drill for Fleeches (Bot::NoSaveInShelter). The
// Fleeches come down at the drills' phase of when they were set loose: a save inside the corner replayed the same death eight times, f=238515.
TEST(BotDrillShelter, NoCheckpointWhileCrouchedInTheCornerForFleeches)
{
    EXPECT_FALSE(::Bot::Bot::NoSaveInShelter(true));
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
