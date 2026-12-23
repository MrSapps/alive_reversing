#include "BotTestsShared.hpp"

TEST(BotMines, ItsBoxChangesWithItsAnimationAndThatIsToldAheadToo)
{
    BombCycle cycle;
    TestMine mine = BoxMine();
    mine.mPulses = true;
    u32 frame = 0;
    // Seen for a few frames only: as wide as it has been so far, whenever
    for (frame = 1; frame <= 6; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    {
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 0, box));
        const s32 x = mine.Seen(7).mX / 256;
        const s32 y = mine.Seen(7).mY / 256;
        EXPECT_EQ(box.mX1, x - 15);
        EXPECT_EQ(box.mX2, x + 14);
        EXPECT_EQ(box.mY1, y - 27);
        EXPECT_EQ(box.mY2, y - 4);
    }
    for (; frame <= 200; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    ASSERT_TRUE(cycle.Known(7));
    // Round its track and round its animation: the box it will have then, not the one it has now
    s32 differs = 0;
    for (s32 ahead = 0; ahead <= 300; ahead++)
    {
        TestMine then = mine;
        for (s32 i = 0; i < ahead; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, ahead, box));
        const BombCycle::Seen real = then.Seen(7);
        EXPECT_TRUE(SameBox(box, real, 3)) << ahead;
        // (how wide it is, to the pixel)
        EXPECT_EQ(box.mX2 - box.mX1, real.mRight - real.mLeft) << ahead;
        EXPECT_EQ(box.mY2 - box.mY1, real.mBottom - real.mTop) << ahead;
        differs += real.mLeft != mine.Seen(7).mLeft ? 1 : 0;
    }
    EXPECT_GT(differs, 200);
    // Not seen for a while, its animation is anywhere: as wide as it gets again, until that has come round twice
    for (s32 i = 0; i < 5; i++)
    {
        mine.Step();
    }
    frame += 5;
    cycle.Observe(frame, 5, {mine.Seen(7)});
    for (s32 i = 0; i < 10; i++)
    {
        mine.Step();
        cycle.Observe(++frame, 5, {mine.Seen(7)});
    }
    {
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 3, box));
        EXPECT_EQ(box.mX2 - box.mX1, 14 + 16);
    }
    for (s32 i = 0; i < 20; i++)
    {
        mine.Step();
        cycle.Observe(++frame, 5, {mine.Seen(7)});
    }
    {
        TestMine then = mine;
        for (s32 i = 0; i < 3; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 3, box));
        EXPECT_EQ(box.mX2 - box.mX1, then.Seen(7).mRight - then.Seen(7).mLeft);
    }
}

TEST(BotMines, ALapOnceWatchedIsKeptWhileTheMineIsOutOfSight)
{
    BombCycle cycle;
    TestMine mine = BoxMine();
    u32 frame = 0;
    for (frame = 1; frame <= 200; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    ASSERT_TRUE(cycle.Known(7));
    const s32 lap = cycle.Lap256(7);
    // Frames missed (a rewind): where it is on its lap is found again, and how it moves a frame later
    for (s32 i = 0; i < 30; i++)
    {
        mine.Step();
    }
    frame += 30;
    cycle.Observe(frame, 5, {mine.Seen(7)});
    EXPECT_FALSE(cycle.Known(7));
    EXPECT_EQ(cycle.Lap256(7), lap);
    mine.Step();
    cycle.Observe(++frame, 5, {mine.Seen(7)});
    EXPECT_TRUE(cycle.Known(7));
    {
        TestMine then = mine;
        for (s32 i = 0; i < 100; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 100, box));
        EXPECT_TRUE(SameBox(box, then.Seen(7), 3));
    }
    // Its screen gone, it is gone; back, it starts from a stand where it was put: on the lap that is known, but
    // not at its pace yet
    for (s32 i = 0; i < 50; i++)
    {
        cycle.Observe(++frame, 5, {});
    }
    EXPECT_EQ(cycle.Count(), 0);
    EXPECT_FALSE(cycle.Known(7));
    EXPECT_FALSE(cycle.Hits(false, 0, BombCycle::Box{3800, 300, 4100, 500}));
    TestMine back = BoxMine();
    back.mAlong = 50.0;
    cycle.Observe(++frame, 5, {back.Seen(7)});
    EXPECT_FALSE(cycle.Known(7));
    s32 knownAfter = -1;
    for (s32 i = 1; i <= 40; i++)
    {
        back.Step();
        cycle.Observe(++frame, 5, {back.Seen(7)});
        if (cycle.Known(7) && knownAfter < 0)
        {
            knownAfter = i;
        }
    }
    // (half a pixel a frame faster each frame up to 6.734: 14 frames)
    EXPECT_GE(knownAfter, 9);
    EXPECT_LE(knownAfter, 15);
    EXPECT_EQ(cycle.Lap256(7), lap);
    {
        TestMine then = back;
        for (s32 i = 0; i < 100; i++)
        {
            then.Step();
        }
        BombCycle::Box box;
        ASSERT_TRUE(cycle.At(7, 100, box));
        EXPECT_TRUE(SameBox(box, then.Seen(7), 3));
    }
    // One that keeps still is known as soon as it has for a while: it is where it is
    TestMine parked = BoxMine();
    parked.mPace = 0.0;
    BombCycle still;
    for (u32 f = 1; f <= static_cast<u32>(BombCycle::kStill); f++)
    {
        still.Observe(f, 5, {parked.Seen(9)});
        EXPECT_FALSE(still.Known(9));
    }
    still.Observe(static_cast<u32>(BombCycle::kStill) + 1, 5, {parked.Seen(9)});
    EXPECT_TRUE(still.Known(9));
    EXPECT_TRUE(still.Hits(false, 500, BombCycle::Box{3870, 320, 3880, 330}));
    EXPECT_FALSE(still.Hits(false, 500, BombCycle::Box{3900, 320, 3910, 330}));
    // Another path: all of it forgotten
    cycle.Observe(++frame, 6, {back.Seen(7)});
    EXPECT_EQ(cycle.Lap256(7), 0);
}

TEST(BotMines, ATrackThatLeadsIntoARoundGoesRoundFromWhereItComesBack)
{
    const std::vector<BombCycle::Track> tracks = BombCycle::Tracks(LassoTrack());
    ASSERT_EQ(tracks.size(), 1u);
    EXPECT_EQ(tracks[0].mXs, (std::vector<s32>{1000, 1200, 1300, 1300, 1200, 1200}));
    EXPECT_EQ(tracks[0].mYs, (std::vector<s32>{100, 100, 100, 200, 200, 100}));
    EXPECT_EQ(tracks[0].mLoopFrom, 1);
    EXPECT_EQ(tracks[0].mWakeSwitch, 35);
    EXPECT_EQ(tracks[0].mStartX, 1014);
    EXPECT_EQ(tracks[0].mStartY, 100);
    // (one that is closed comes round from its first corner; one that doesn't come round, from none)
    EXPECT_EQ(BombCycle::Tracks(BoxTrack())[0].mLoopFrom, 0);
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

TEST(BotMines, WhereHeIsFrameByFrameOfAHopAndAFallIsAsMeasured)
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

TEST(BotNav, AnOpenTrapDoorIsHoppedOverAndNotFallenThroughIntoADeathDrop)
{
    // The Barracks' path 5: floors with trap doors between them, open until a lever shuts them, a death drop
    // under all of it and a floor below that (which nobody comes down to alive)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 240, 400, 240, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 200, 100, 250, 120);
    trap.mSwitch = 7;
    trap.mStartClosed = false;
    in.mFeatures.push_back(trap);
    {
        NavGraph g;
        g.Build(in);
        const s32 before = g.NodeAt(187, 100, false);
        const s32 after = g.NodeAt(262, 100, false);
        const s32 on = g.NodeAt(212, 100, false);
        ASSERT_GE(on, 0);
        ASSERT_EQ(g.Nodes()[on].mTrapDoor, 0);
        // Over it either way, while it is open (its switch off: it starts open); shut it is walked over
        const NavEdge* hop = FindEdge(g, before, after, EdgeKind::eHop);
        ASSERT_NE(hop, nullptr) << g.Text();
        s32 sw = 0;
        s32 value = -1;
        ASSERT_TRUE(g.Condition(*hop, &sw, &value));
        EXPECT_EQ(sw, 7);
        EXPECT_EQ(value, 0);
        const NavEdge* back = FindEdge(g, after, before, EdgeKind::eHop);
        ASSERT_NE(back, nullptr);
        ASSERT_TRUE(g.Condition(*back, &sw, &value));
        EXPECT_EQ(value, 0);
        const NavEdge* walk = FindEdge(g, before, on, EdgeKind::eWalk);
        ASSERT_NE(walk, nullptr);
        ASSERT_TRUE(g.Condition(*walk, &sw, &value));
        EXPECT_EQ(sw, 7);
        EXPECT_EQ(value, 1);
        // (not from on it, nor onto it)
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(287, 100, false), EdgeKind::eHop), nullptr);
        EXPECT_EQ(FindEdge(g, g.NodeAt(162, 100, false), g.NodeAt(237, 100, false), EdgeKind::eHop), nullptr);
        // Through it there is the floor below
        EXPECT_NE(FindEdge(g, before, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr) << g.Text();
        EXPECT_NE(FindEdge(g, on, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
    }
    // (AO the same. A trap door two of its cells wide, wherever those are.)
    {
        NavInput flat = AoInput();
        flat.mLines.push_back(Line(0, 100, 2000, 100, 0));
        NavGraph cells;
        cells.Build(flat);
        std::vector<s32> xs;
        for (const NavNode& n : cells.Nodes())
        {
            xs.push_back(n.mX);
        }
        std::sort(xs.begin(), xs.end());
        ASSERT_GE(xs.size(), 12u);
        const s32 left = (xs[4] + xs[5]) / 2;
        const s32 right = (xs[6] + xs[7]) / 2;
        NavInput ao = AoInput();
        ao.mLines.push_back(Line(0, 100, left, 100, 0));
        ao.mLines.push_back(Line(right, 100, 2000, 100, 0));
        NavFeature door = Feature(FeatureKind::eTrapDoor, left, 100, right, 120);
        door.mSwitch = 7;
        door.mStartClosed = true;
        ao.mFeatures.push_back(door);
        NavGraph g;
        g.Build(ao);
        ASSERT_GE(g.NodeAt(xs[5], 100, false), 0);
        ASSERT_GE(g.Nodes()[g.NodeAt(xs[5], 100, false)].mTrapDoor, 0) << g.Text();
        ASSERT_GE(g.Nodes()[g.NodeAt(xs[6], 100, false)].mTrapDoor, 0);
        ASSERT_LT(g.Nodes()[g.NodeAt(xs[4], 100, false)].mTrapDoor, 0);
        ASSERT_LT(g.Nodes()[g.NodeAt(xs[7], 100, false)].mTrapDoor, 0);
        // (every hop there is is over it, and only while it is open: its switch on, as it starts shut)
        s32 hops = 0;
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop)
            {
                hops++;
                s32 sw = 0;
                s32 value = -1;
                EXPECT_TRUE(g.Condition(e, &sw, &value)) << g.Nodes()[e.mFrom].mX << " to " << g.Nodes()[e.mTo].mX;
                EXPECT_EQ(sw, 7);
                EXPECT_EQ(value, 1);
            }
        }
        EXPECT_GE(hops, 2);
    }
    // With a death drop between: no way down through it
    in.mFeatures.push_back(Feature(FeatureKind::eDeathDrop, 100, 180, 400, 204));
    {
        NavGraph g;
        g.Build(in);
        const s32 before = g.NodeAt(187, 100, false);
        const s32 on = g.NodeAt(212, 100, false);
        EXPECT_EQ(FindEdge(g, before, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(237, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_NE(FindEdge(g, before, g.NodeAt(262, 100, false), EdgeKind::eHop), nullptr);
    }
    // However far down the floor below is, without one (Rupture Farms' path 16 is left so)
    {
        NavInput deep;
        deep.mLines.push_back(Line(0, 100, 200, 100, 0));
        deep.mLines.push_back(Line(250, 100, 400, 100, 0));
        deep.mLines.push_back(Line(0, 400, 400, 400, 0));
        deep.mFeatures.push_back(trap);
        NavGraph g;
        g.Build(deep);
        EXPECT_NE(FindEdge(g, g.NodeAt(212, 100, false), g.NodeAt(212, 400, false), EdgeKind::eFall), nullptr);
    }
}

TEST(BotNav, ALiftIsRiddenNoFurtherThanTheStopItsRideEndsAt)
{
    // The Barracks' path 5: a lift a lever brings up from the bottom of its shaft, past a stop that is the end
    // of the ride down ("bottom floor"), to the top. He rides it between the top and that stop and no lower.
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mLines.push_back(Line(0, 500, 100, 500, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 100, 100, 176, 124);
    top.mC = 1;
    NavFeature mid = Feature(FeatureKind::eLiftStop, 100, 300, 176, 324);
    mid.mC = 2;
    NavFeature low = Feature(FeatureKind::eLiftStop, 100, 500, 176, 524);
    low.mC = 2;
    in.mFeatures = {top, mid, low};
    {
        NavGraph g;
        g.Build(in);
        const s32 a = g.NodeAt(137, 100, false);
        const s32 b = g.NodeAt(137, 300, false);
        const s32 c = g.NodeAt(137, 500, false);
        EXPECT_TRUE(HasEdge(g, a, b, EdgeKind::eLift)) << g.Text();
        EXPECT_TRUE(HasEdge(g, b, a, EdgeKind::eLift));
        EXPECT_FALSE(HasEdge(g, a, c, EdgeKind::eLift));
        EXPECT_FALSE(HasEdge(g, b, c, EdgeKind::eLift));
        // (up from the bottom it goes: nothing ends the ride up before the top)
        EXPECT_TRUE(HasEdge(g, c, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, c, a, EdgeKind::eLift));
    }
    // A stop that ends the ride up, in the middle: not on up past it, nor up from it
    in.mFeatures[1].mC = 1;
    {
        NavGraph g;
        g.Build(in);
        const s32 a = g.NodeAt(137, 100, false);
        const s32 b = g.NodeAt(137, 300, false);
        const s32 c = g.NodeAt(137, 500, false);
        EXPECT_FALSE(HasEdge(g, c, a, EdgeKind::eLift)) << g.Text();
        EXPECT_FALSE(HasEdge(g, b, a, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, c, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, a, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, a, c, EdgeKind::eLift));
    }
    // With stops that end nothing it is ridden all the way either way
    in.mFeatures[0].mC = 0;
    in.mFeatures[1].mC = 0;
    in.mFeatures[2].mC = 0;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_TRUE(HasEdge(g, g.NodeAt(137, 100, false), g.NodeAt(137, 500, false), EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, g.NodeAt(137, 500, false), g.NodeAt(137, 100, false), EdgeKind::eLift));
    }
}

TEST(BotNav, AHopCatchesNoLedgeItHasDroppedBelowTheReachOf)
{
    // The Barracks' path 5: from 3637,1500 at the ledge 80 up that ends 88 off he fell past it into the pit. A hop
    // is level for three cells and then drops: 51 by 88 out.
    const auto caught = [](s32 out, s32 rise)
    {
        NavGraph g;
        g.Build(HopToLedge(out, rise));
        const s32 from = g.NodeAt(112, 200, false);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == from && e.mKind == EdgeKind::eHop && g.Nodes()[e.mTo].mY == 200 - rise)
            {
                return true;
            }
        }
        return false;
    };
    // Three cells out (the edge starts 63 off): caught 80 up
    EXPECT_TRUE(caught(63, 80));
    // Four cells out (88 off): not 80 up, nor 40; level with him and a little over, yes
    EXPECT_FALSE(caught(88, 80));
    EXPECT_FALSE(caught(88, 40));
    EXPECT_TRUE(caught(88, 30));
    EXPECT_TRUE(caught(88, 0));
}

TEST(BotNav, ARunningJumpEndsAtTheLedgeItCatchesOnItsWayUpNotTheOneBeyond)
{
    // The Barracks' path 5 (3300 and 1300 off): off 3637,1500 over the pit, a ledge 80 up whose edge ends 88 off
    // and, under and beyond it, a floor at his own height with an edge of its own. He ends hung from the upper one.
    NavInput in;
    in.mLines.push_back(Line(325, 200, 550, 200, 0));
    in.mLines.push_back(Line(200, 120, 250, 120, 0));
    in.mLines.push_back(Line(150, 200, 225, 200, 0));
    NavFeature upper = Feature(FeatureKind::eEdge, 225, 120, 249, 144);
    upper.mA = 1;
    upper.mDir = 0;
    NavFeature lower = Feature(FeatureKind::eEdge, 200, 200, 233, 228);
    lower.mA = 1;
    lower.mDir = 0;
    in.mFeatures = {upper, lower};
    const auto jumps = [](const NavGraph& g, s32 y)
    {
        s32 count = 0;
        for (const NavEdge& e : g.Edges())
        {
            count += e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mFrom].mY == 200 && g.Nodes()[e.mFrom].mX >= 325 && g.Nodes()[e.mTo].mY == y && g.Nodes()[e.mTo].mX < 300 ? 1 : 0;
        }
        return count;
    };
    {
        NavGraph g;
        g.Build(in);
        ASSERT_GE(g.NodeAt(237, 120, false), 0);
        ASSERT_GE(g.NodeAt(212, 200, false), 0);
        EXPECT_GE(jumps(g, 120), 1) << g.Text();
        EXPECT_EQ(jumps(g, 200), 0) << g.Text();
        // (off the last cell of the floor, 337: the edge ends 88 from it)
        const NavEdge* up = FindEdge(g, g.NodeAt(362, 200, false), g.NodeAt(237, 120, false), EdgeKind::eRunJump);
        ASSERT_NE(up, nullptr) << g.Text();
        EXPECT_EQ(up->mX, 337);
    }
    // An edge that ends 93 off is out of its reach: then it is the lower one the jump ends at
    in.mFeatures[0].mX2 = 244;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_EQ(jumps(g, 120), 0) << g.Text();
        EXPECT_GE(jumps(g, 200), 1) << g.Text();
    }
    // As without the upper ledge
    in.mFeatures = {lower};
    {
        NavGraph g;
        g.Build(in);
        EXPECT_GE(jumps(g, 200), 1) << g.Text();
    }
}

TEST(BotDomain, AUxbInTheWayIsTurnedOffFromTheCellBesideItAndIsFloorAfter)
{
    NavGraph g;
    g.Build(CorridorWithUxb());
    World world;
    for (u32 i = 0; i < 6; i++)
    {
        Entity uxb = MakeEntity(EntityKind::eUxb, 4000 + i, 300 + i * 25, 80, 324 + i * 25, 104);
        uxb.mSwitch = World::HazardSwitch(uxb.mId);
        world.mEntities.push_back(uxb);
    }
    EXPECT_EQ(world.Switch(World::HazardSwitch(4000)), 0);
    const s32 start = g.NodeAt(12, 100, false);
    {
        const Domain domain = Domain::Build(g, world, start, nullptr);
        const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
        ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << domain.Text() << g.Text();
        // The first of them first, from the cell on his side of it
        const DomainStep* first = nullptr;
        for (s32 step : plan.mSteps)
        {
            const DomainStep& s = domain.mSteps[domain.mActions[step].mTag];
            if (s.mKind == StepKind::eDisarm && !first)
            {
                first = &s;
            }
        }
        ASSERT_NE(first, nullptr) << domain.Text();
        EXPECT_EQ(first->mEntity, 4000u);
        EXPECT_EQ(g.Nodes()[first->mEdge].mX, 287);
        EXPECT_EQ(g.Nodes()[first->mEdge].mY, 100);
        // From either side of each there is a way to do it; from a cell with a UXB of its own, once that is off
        s32 ways = 0;
        bool fromNext = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& s = domain.mSteps[a.mTag];
            if (s.mKind != StepKind::eDisarm)
            {
                continue;
            }
            ways++;
            ASSERT_EQ(a.mEffects.size(), 1u);
            EXPECT_EQ(a.mEffects[0].mKey, Key::Switch(World::HazardSwitch(s.mEntity)));
            EXPECT_EQ(a.mEffects[0].mValue, 1);
            if (s.mEntity == 4000 && g.Nodes()[s.mEdge].mX == 337)
            {
                fromNext = true;
                ASSERT_EQ(a.mPre.size(), 2u);
                EXPECT_EQ(a.mPre[1].mKey, Key::Switch(World::HazardSwitch(4001)));
                EXPECT_EQ(a.mPre[1].mValue, 1);
            }
            if (s.mEntity == 4000 && g.Nodes()[s.mEdge].mX == 287)
            {
                EXPECT_EQ(a.mPre.size(), 1u);
            }
        }
        EXPECT_EQ(ways, 12);
        EXPECT_TRUE(fromNext);
    }
    // Off, they are floor: nothing to turn off, and walked over
    for (Entity& e : world.mEntities)
    {
        e.mGone = true;
    }
    EXPECT_EQ(world.Switch(World::HazardSwitch(4000)), 1);
    {
        const Domain domain = Domain::Build(g, world, start, nullptr);
        const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
        ASSERT_TRUE(plan.mFound) << plan.mMiss;
        for (const DomainStep& s : domain.mSteps)
        {
            EXPECT_NE(s.mKind, StepKind::eDisarm);
        }
    }
    // With no UXB the world knows of (AO, where the bot does not turn them off) there is no way through
    {
        World none;
        const Domain domain = Domain::Build(g, none, start, nullptr);
        const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, domain.mActions);
        EXPECT_FALSE(plan.mFound);
    }
}

TEST(BotMines, WhereHeIsFrameByFrameOfARunningJumpThatEndsHungFromALedgeIsAsMeasured)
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

TEST(BotNav, FromALiftsPlatformALedgeIsHoppedTo)
{
    // The Barracks' path 5: off the lift at 1362,960 to the ledge at 1437,900, the walkthrough's "hop right and
    // hoist up". (He is only ever on the platform where the lift is.)
    NavInput in;
    in.mLines.push_back(Line(0, 200, 100, 200, 0));
    in.mLines.push_back(Line(225, 140, 325, 140, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 200, 176, 224));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 500, 176, 524));
    NavFeature ledge = Feature(FeatureKind::eEdge, 225, 140, 249, 164);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 on = g.NodeAt(162, 200, false);
    const s32 up = g.NodeAt(237, 140, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(up, 0);
    ASSERT_GE(g.Nodes()[on].mLiftStop, 0);
    EXPECT_NE(FindEdge(g, on, up, EdgeKind::eHop), nullptr) << g.Text();
}

TEST(BotMines, WhereHeIsFrameByFrameOfARideOnALiftIsAsMeasured)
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

TEST(BotNav, OffAShortLedgeARunningJumpCatchesTheEdgeOfTheLedgeAcross)
{
    // The Barracks' path 7 (the ledges at 720 in its middle): a ledge three cells long, a gap five cells wide and
    // the edge of the ledge across, which faces him. With one cell of run he is hung from it.
    NavInput in;
    in.mLines.push_back(Line(300, 200, 375, 200, 0));
    in.mLines.push_back(Line(75, 200, 200, 200, 0));
    NavFeature edge = Feature(FeatureKind::eEdge, 175, 200, 205, 224);
    edge.mA = 1;
    edge.mDir = 0;
    in.mFeatures.push_back(edge);
    {
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(337, 200, false);
        const s32 to = g.NodeAt(187, 200, false);
        ASSERT_GE(from, 0);
        ASSERT_GE(to, 0);
        const NavEdge* jump = FindEdge(g, from, to, EdgeKind::eRunJump);
        ASSERT_NE(jump, nullptr) << g.Text();
        EXPECT_EQ(jump->mX, 312);
        EXPECT_EQ(jump->mFeature, 0);
        EXPECT_TRUE(jump->mLeft);
    }
    // An edge that is only caught going the other way is none
    in.mFeatures[0].mDir = 1;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_EQ(FindEdge(g, g.NodeAt(337, 200, false), g.NodeAt(187, 200, false), EdgeKind::eRunJump), nullptr) << g.Text();
    }
    // Nor one a cell further off
    in.mFeatures[0].mDir = 0;
    in.mFeatures[0].mX1 = 150;
    in.mFeatures[0].mX2 = 180;
    {
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            EXPECT_FALSE(e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mFrom].mX >= 300 && g.Nodes()[e.mTo].mX < 300) << g.Text();
        }
    }
}

TEST(BotDomain, TheFloorByALockerForGunsIsKeptOffWhileANakedSligThatIsAwakeCanGetToIt)
{
    // The Barracks' Slig bunks: naked Sligs with a panic switch, a locker along their floor, and something shut
    // between one of them and it
    World world;
    Entity locker = MakeEntity(EntityKind::ePantsLocker, 7000, 500, 80, 524, 104);
    locker.mSwitch = World::HazardSwitch(locker.mId);
    world.mEntities.push_back(locker);
    Entity asleep = MakeEntity(EntityKind::eCrawler, 7001, 100, 80, 124, 104);
    asleep.mInputs[0] = 38;
    asleep.mInputs[1] = 7000;
    world.mEntities.push_back(asleep);
    Entity penned = MakeEntity(EntityKind::eCrawler, 7002, 800, 80, 824, 104);
    penned.mInputs[0] = 1;
    penned.mInputs[1] = 7000;
    penned.mInputs[2] = 79;
    penned.mInputs[3] = 1;
    world.mEntities.push_back(penned);
    const s32 sw = World::HazardSwitch(7000);
    // Asleep, and the one that is always awake shut in: clear
    EXPECT_EQ(world.Switch(sw), 1);
    // The panic switch on: not clear, until that one is gone
    world.mSwitches[38] = 1;
    EXPECT_EQ(world.Switch(sw), 0);
    world.mEntities[1].mGone = true;
    EXPECT_EQ(world.Switch(sw), 1);
    // What shut the other in open: not clear, until that one is gone
    world.mSwitches[79] = 1;
    EXPECT_EQ(world.Switch(sw), 0);
    world.mEntities[2].mGone = true;
    EXPECT_EQ(world.Switch(sw), 1);
    // An armed Slig about by the locker, awake and not his: not clear
    SligAt slig;
    slig.mX = 700;
    slig.mY = 100;
    world.mSligs.push_back(slig);
    EXPECT_EQ(world.Switch(sw), 0);
    world.mSligs[0].mX = 512 + World::kLockerReach + 1;
    EXPECT_EQ(world.Switch(sw), 1);
    world.mSligs[0].mX = 700;
    world.mSligs[0].mPossessed = true;
    EXPECT_EQ(world.Switch(sw), 1);
    world.mSligs[0].mPossessed = false;
    world.mSligs[0].mY = 200;
    EXPECT_EQ(world.Switch(sw), 1);
    // (one of another locker's is nothing to this one)
    Entity other = MakeEntity(EntityKind::eCrawler, 7003, 300, 80, 324, 104);
    other.mInputs[0] = 1;
    other.mInputs[1] = 7999;
    world.mEntities.push_back(other);
    EXPECT_EQ(world.Switch(sw), 1);
}

TEST(BotSlogs, APenIsOpenWithABoneOnItOrWithItsSlogsOutAtABoneOnTheScreenShown)
{
    World world = PenWorld();
    const s32 sw = world.mEntities[0].mSwitch;
    EXPECT_EQ(world.Switch(sw), 0);
    RockAt bone;
    bone.mX = 200;
    bone.mY = 100;
    world.mBones.push_back(bone);
    EXPECT_EQ(world.Switch(sw), 1);
    // A bone off the stretch, on the screen shown: nothing to a Slog that waits where the map put it
    world.mBones[0].mX = 500;
    world.mBones[0].mShown = true;
    EXPECT_EQ(world.Switch(sw), 0);
    EXPECT_FALSE(world.SlogsOut(world.mEntities[0]));
    // The Slog is out after him: it goes for that bone, and the stretch is empty
    world.mEntities[0].mLive = true;
    world.mEntities[0].mState = 1;
    EXPECT_TRUE(world.SlogsOut(world.mEntities[0]));
    EXPECT_EQ(world.Switch(sw), 1);
    // (not for a bone on another screen)
    world.mBones[0].mShown = false;
    EXPECT_EQ(world.Switch(sw), 0);
    // (nor with a second Slog of the stretch still where it was put)
    world.mBones[0].mShown = true;
    Entity second = world.mEntities[0];
    second.mId = 8;
    second.mSwitch = World::HazardSwitch(8);
    second.mLive = true;
    second.mState = 0;
    world.mEntities.push_back(second);
    EXPECT_FALSE(world.SlogsOut(world.mEntities[0]));
    EXPECT_EQ(world.Switch(sw), 0);
}

TEST(BotSlogs, ASlogThatIsAfterHimIsFedByABoneOnTheScreenShownAndTheFloorBetweenPensIsShutWithoutOne)
{
    World world;
    SlogAt slog;
    slog.mX = 450;
    slog.mY = 100;
    world.mSlogs.push_back(slog);
    World::SlogFloor floor;
    floor.mSwitch = World::SlogFloorSwitch(100, 1);
    floor.mX1 = 375;
    floor.mX2 = 749;
    floor.mFloorY = 100;
    world.mSlogFloors.push_back(floor);
    // No Slog after him: the stretch is free to walk
    EXPECT_EQ(world.Switch(floor.mSwitch), 1);
    // (and at a run from one that is after him it is where he runs)
    world.mSlogs[0].mChasing = true;
    EXPECT_EQ(world.Switch(floor.mSwitch), 0);
    world.mFleeing = true;
    EXPECT_EQ(world.Switch(floor.mSwitch), 1);
    world.mFleeing = false;
    world.mSlogs[0].mChasing = false;
    EXPECT_FALSE(world.SlogFed(world.mSlogs[0]));
    world.mSlogs[0].mChasing = true;
    EXPECT_EQ(world.Switch(floor.mSwitch), 0);
    RockAt bone;
    bone.mX = 600;
    bone.mY = 100;
    world.mBones.push_back(bone);
    // (a bone that is not on the screen shown is none)
    EXPECT_EQ(world.Switch(floor.mSwitch), 0);
    EXPECT_FALSE(world.SlogFed(world.mSlogs[0]));
    world.mBones[0].mShown = true;
    EXPECT_EQ(world.Switch(floor.mSwitch), 1);
    EXPECT_TRUE(world.SlogFed(world.mSlogs[0]));
    // (one that waits where the map put it takes no notice of that bone)
    world.mSlogs[0].mChasing = false;
    EXPECT_FALSE(world.SlogFed(world.mSlogs[0]));
    world.mSlogs[0].mChasing = true;
    // (one on another floor is none either)
    world.mBones[0].mY = 400;
    EXPECT_EQ(world.Switch(floor.mSwitch), 0);
}

TEST(BotDomain, ATimerTriggerTogglesItsOutputsAndALogicThatTogglesTurnsItsOutputBack)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = ToggleWorld();
    // Its outputs off: they come on with it, and the logic's output is left alone (it is off)
    Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Action* on = ActionNamed(domain, "Use Lever#1 sw51 on");
    ASSERT_NE(on, nullptr) << domain.Text();
    EXPECT_TRUE(Gives(*on, Key::Switch(105), 1));
    EXPECT_TRUE(Gives(*on, Key::Switch(106), 1));
    EXPECT_FALSE(Gives(*on, Key::Switch(107), 0));
    // Its outputs on, and the logic's output with them: toggled they go off, both at once, and the output with them
    world.mSwitches[105] = 1;
    world.mSwitches[106] = 1;
    world.mSwitches[107] = 1;
    domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    on = ActionNamed(domain, "Use Lever#1 sw51 on");
    ASSERT_NE(on, nullptr) << domain.Text();
    EXPECT_TRUE(Gives(*on, Key::Switch(105), 0));
    EXPECT_TRUE(Gives(*on, Key::Switch(106), 0));
    EXPECT_TRUE(Gives(*on, Key::Switch(107), 0));
    EXPECT_FALSE(Gives(*on, Key::Switch(105), 1));
}

TEST(BotDomain, LeversThatOnlyCountPulledWithinAShortWhileOfEachOtherAreForAMudokonAndHim)
{
    NavGraph g;
    g.Build(CorridorWithDoor());
    World world = TwoLevers(30);
    Team team;
    std::vector<Goap::Fact> pre;
    // No Mudokon: nobody for the second lever
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 4, 300, 80, 324, 100));
    ASSERT_TRUE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    EXPECT_EQ(team.mWheels.size(), 2u);
    ASSERT_EQ(team.mMuds.size(), 1u);
    EXPECT_EQ(team.mMuds[0], 4u);
    // (his own is the one furthest from where the Mudokon comes from)
    EXPECT_EQ(team.mAbeWheel, 1u);
    const Domain domain = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    EXPECT_NE(ActionNamed(domain, "Work together"), nullptr) << domain.Text();
    // With time enough between them he pulls both himself
    world.mEntities[2].mState = 200;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
    // (and a logic with no delay at all is not one of these)
    world.mEntities[2].mState = 0;
    EXPECT_FALSE(Domain::PlanTogether(g, world, world.mEntities[2], team, pre));
}

TEST(BotDomain, ElectricWallsAcrossASligsFloorAreTheWayToBeRidOfItAndTheFloorIsDearUntilTheyHave)
{
    NavGraph g;
    g.Build(ZapRoom());
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 9, 325, 76, 349, 100));
    Domain domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    const Goap::Action* zap = ActionNamed(domain, "ElectricWall sw30 gets Slig#9");
    ASSERT_NE(zap, nullptr) << domain.Text();
    EXPECT_TRUE(Wants(*zap, Key::Switch(30), 1));
    EXPECT_TRUE(Gives(*zap, Key::Mud(9), 2));
    EXPECT_EQ(domain.mSteps[zap->mTag].mKind, StepKind::eZapWait);
    // Along that floor (the wall is where its regions meet): one way with the Slig gone, and one without that
    // costs more
    s32 with = -1;
    s32 without = -1;
    for (const Goap::Action& a : domain.mActions)
    {
        const DomainStep& step = domain.mSteps[a.mTag];
        if (step.mKind == StepKind::eCross && g.Nodes()[g.Edges()[step.mEdge].mTo].mY == 100)
        {
            (Wants(a, Key::Mud(9), 2) ? with : without) = a.mCost;
        }
    }
    ASSERT_GE(with, 0) << domain.Text();
    ASSERT_GE(without, 0) << domain.Text();
    EXPECT_GT(without, with + 1000);
    // The wall on already and the Slig's beat not seen to go through it: nothing to wait for
    world.mSwitches[30] = 1;
    domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_EQ(ActionNamed(domain, "ElectricWall sw30 gets Slig#9"), nullptr);
    // (seen to: waited for)
    world.mEntities[0].mLive = true;
    world.mEntities[0].mLiveX = 337;
    world.mEntities[0].mLiveY = 100;
    SligAt slig;
    slig.mX = 337;
    slig.mY = 100;
    slig.mBeatMin = 200;
    slig.mBeatMax = 380;
    world.mSligs.push_back(slig);
    domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_NE(ActionNamed(domain, "ElectricWall sw30 gets Slig#9"), nullptr) << domain.Text();
    // (one whose beat stops short of the wall is not)
    world.mSligs[0].mBeatMin = 300;
    domain = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_EQ(ActionNamed(domain, "ElectricWall sw30 gets Slig#9"), nullptr);
}

TEST(BotNav, ARunningJumpUpAHoistFromAStandIsThereOnlyWhereTheFloorBehindIsNoRunUp)
{
    NavGraph walled;
    walled.Build(StandJumpRoom(true));
    const s32 from = walled.NodeAt(87, 200, false);
    const s32 top = walled.NodeAt(162, 120, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(top, 0);
    EXPECT_TRUE(HasStandJump(walled, from, top));
    // (from three cells short of the hoist, and nowhere else)
    EXPECT_FALSE(HasStandJump(walled, walled.NodeAt(112, 200, false), top));
    NavGraph open;
    open.Build(StandJumpRoom(false));
    EXPECT_FALSE(HasStandJump(open, open.NodeAt(87, 200, false), open.NodeAt(162, 120, false)));
}

TEST(BotSlogs, ABoneIsNotThrownWhereItWouldRollOffTheScreen)
{
    NavGraph g;
    g.Build(TwoScreenFloor(false));
    // From the floor itself, along which a bone rolls half a screen (220): whatever throw is taken from any cell of
    // the first screen, the bone is still on that screen when it has rolled
    s32 thrown = 0;
    for (s32 x = 62; x <= 337; x += 25)
    {
        const s32 at = g.NodeAt(x, 200, false);
        ASSERT_GE(at, 0);
        u32 aim = 0;
        s32 frames = 0;
        s32 downX = 0;
        if (Domain::BoneThrow(g, at, 0, 374, 200, aim, frames, &downX))
        {
            thrown++;
            const s32 rest = downX + (aim % 2 == 1 ? -220 : 220);
            EXPECT_GE(rest, 0) << "from " << x << " down at " << downX;
            EXPECT_LE(rest, 374) << "from " << x << " down at " << downX;
        }
    }
    EXPECT_GT(thrown, 0);
    // (a stretch that ends at a wall short of the screen's edge stops it: more throws do)
    s32 walled = 0;
    for (s32 x = 62; x <= 337; x += 25)
    {
        u32 aim = 0;
        s32 frames = 0;
        walled += Domain::BoneThrow(g, g.NodeAt(x, 200, false), 26, 349, 200, aim, frames) ? 1 : 0;
    }
    EXPECT_GT(walled, thrown);
}

TEST(BotSlogs, AStretchComeOntoAlongTheFloorHasItsSlogsDrawnOutAndTheBoneThrownAwayFromIt)
{
    NavGraph g;
    g.Build(TwoScreenFloor(true));
    World world = PenWorld();
    world.mEntities[0].mInputs[4] = 200;
    world.mEntities[0].mY1 = 180;
    world.mEntities[0].mY2 = 200;
    world.mRocks = 2;
    const s32 abe = g.NodeAt(600, 200, false);
    ASSERT_GE(abe, 0);
    Domain domain = Domain::Build(g, world, abe, nullptr);
    const Goap::Action* draw = ActionNamed(domain, "Draw the Slogs out of");
    ASSERT_NE(draw, nullptr) << domain.Text();
    EXPECT_EQ(domain.mSteps[draw->mTag].mKind, StepKind::eDrawSlogs);
    EXPECT_TRUE(Wants(*draw, Key::SlogsOut(7), 0));
    EXPECT_TRUE(Gives(*draw, Key::SlogsOut(7), 1));
    const Goap::Action* away = ActionNamed(domain, "Throw a bone away from");
    ASSERT_NE(away, nullptr) << domain.Text();
    EXPECT_EQ(domain.mSteps[away->mTag].mKind, StepKind::eFeedAway);
    EXPECT_TRUE(Wants(*away, Key::SlogsOut(7), 1));
    EXPECT_TRUE(Gives(*away, Key::Switch(World::HazardSwitch(7)), 1));
    // (two bones: one buys too little)
    EXPECT_EQ(away->mSpend.mValue, 2);
    // (from over the floor, not from on it)
    EXPECT_LE(g.Nodes()[domain.mSteps[away->mTag].mEdge].mY, 150);
    // And no bone thrown onto the stretch from out there: he would have to get round to it
    EXPECT_EQ(ActionNamed(domain, "Throw a bone to the Slogs at 0..374"), nullptr) << domain.Text();
    // (already out: said so at the start)
    world.mEntities[0].mLive = true;
    world.mEntities[0].mState = 1;
    domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::SlogsOut(7)), 1);
}

TEST(BotSlogs, ASlogLooseOnAFloorWithNoStretchIsBaitedUnderAThingThatFallsFromClearOfIt)
{
    NavGraph g;
    g.Build(TwoScreenFloor(false));
    World world;
    world.mRocks = 1;
    const s32 abe = g.NodeAt(600, 120, false);
    ASSERT_GE(abe, 0);
    // Nothing after him: nothing loose
    Domain domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::kSlogLoose), 0);
    SlogAt slog;
    slog.mX = 500;
    slog.mY = 200;
    slog.mChasing = true;
    world.mSlogs.push_back(slog);
    domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::kSlogLoose), 1);
    // (one that is awake and not after him is not loose on him)
    world.mSlogs[0].mChasing = false;
    domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::kSlogLoose), 0);
    world.mSlogs[0].mChasing = true;
    domain = Domain::Build(g, world, abe, nullptr);
    // No thing that falls: nothing to do about it
    EXPECT_EQ(ActionNamed(domain, "Throw a bone under the falling thing"), nullptr);
    // One that falls onto its floor just past the ledge's end (the ledge's last cell is within its reach)
    RockAt faller;
    faller.mX = 637;
    faller.mY = 20;
    faller.mFallIn = 10;
    world.mFallers.push_back(faller);
    domain = Domain::Build(g, world, abe, nullptr);
    const Goap::Action* bait = ActionNamed(domain, "Throw a bone under the falling thing at 637");
    ASSERT_NE(bait, nullptr) << domain.Text();
    EXPECT_EQ(domain.mSteps[bait->mTag].mKind, StepKind::eBaitSlog);
    EXPECT_TRUE(Wants(*bait, Key::kSlogLoose, 1));
    EXPECT_TRUE(Gives(*bait, Key::kSlogLoose, 0));
    EXPECT_EQ(bait->mSpend.mValue, 1);
    // (thrown from the ledge, and from clear of where it comes down)
    const NavNode& stand = g.Nodes()[domain.mSteps[bait->mTag].mEdge];
    EXPECT_EQ(stand.mY, 120);
    EXPECT_GE(std::abs(stand.mX - 637), 60);
    // (one whose reach the ledge's last cell is in: not thrown under from that cell, though it is the one the
    // bone would lie nearest from)
    for (s32 fx = 560; fx <= 700; fx += 5)
    {
        world.mFallers[0].mX = fx;
        domain = Domain::Build(g, world, abe, nullptr);
        if (const Goap::Action* close = ActionNamed(domain, "Throw a bone under the falling thing at " + std::to_string(fx)))
        {
            EXPECT_GE(std::abs(g.Nodes()[domain.mSteps[close->mTag].mEdge].mX - fx), 60) << fx;
        }
    }
    world.mFallers[0].mX = 637;
    // One that falls once only (no interval known) is no such thing
    world.mFallers[0].mFallIn = -1;
    domain = Domain::Build(g, world, abe, nullptr);
    EXPECT_EQ(ActionNamed(domain, "Throw a bone under the falling thing"), nullptr);
    // And on a floor with a stretch of Slogs' own the bones are what opens and shuts it: not loose
    world.mFallers[0].mFallIn = 10;
    World penned = PenWorld();
    penned.mEntities[0].mInputs[4] = 200;
    penned.mSlogs = world.mSlogs;
    penned.mFallers = world.mFallers;
    domain = Domain::Build(g, penned, abe, nullptr);
    EXPECT_EQ(domain.mStart.Get(Key::kSlogLoose), 0);
}

TEST(BotFallers, AThingThatFallsTooOftenIsWaitedForFromTheCellBesideWhereItComesDown)
{
    const CrateFloor room(0, 20);
    s32 last = -1;
    // From three cells off: to the cell beside it first (the next one in is under it)
    GoToTask::FallerCall call = room.Ask(3, last, 0);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eBeside);
    EXPECT_EQ(call.mBeside, room.mLeverX + room.mStep);
    EXPECT_FALSE(call.mUnder);
    // (what it had left is kept for the next asking)
    EXPECT_EQ(last, call.mLeft);
    EXPECT_GT(call.mNeed, call.mLeft);
    // (not while he is still on the move)
    EXPECT_EQ(room.Ask(3, last, 0, false).mKind, GoToTask::FallerCall::eWait);
    // There: waited for
    call = room.Ask(1, last, 0);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eWait);
    ASSERT_NE(call.mWhat, nullptr);
    EXPECT_EQ(call.mWhat->mX, room.mLeverX - 9);
    // A crate 16 left of the lever's cell: his box there is clear of its box, and that is the cell beside it
    CrateFloor off(0, 20);
    off.mWorld.mFallers[0].mX -= 7;
    off.mWorld.mFallers[0].mBoxX1 -= 7;
    off.mWorld.mFallers[0].mBoxX2 -= 7;
    last = -1;
    call = off.Ask(3, last, 0);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eBeside);
    EXPECT_EQ(call.mBeside, off.mLeverX);
    // (with no box given for it, the cell before: within reach of it is under it)
    off.mWorld.mFallers[0].mBoxX1 = 0;
    off.mWorld.mFallers[0].mBoxX2 = 0;
    last = -1;
    EXPECT_EQ(off.Ask(3, last, 0).mBeside, off.mLeverX + off.mStep);
    // (one that is not set going falls on nobody)
    CrateFloor still(0, -1);
    EXPECT_EQ(still.Ask(3, last, 0).mKind, GoToTask::FallerCall::eGo);
}

TEST(BotFallers, HeSetsOffFromBesideItJustBeforeItIsDownAndNotSooner)
{
    // His box is 11 from its box: in under it some 9 frames after he sets off. Four frames from the floor: go.
    s32 last = 30;
    CrateFloor low(110, 0);
    GoToTask::FallerCall call = low.Ask(1, last, 5);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    EXPECT_TRUE(call.mAllButDown);
    EXPECT_EQ(call.mEnters, 9);
    EXPECT_LE(call.mLeft + 5, call.mEnters);
    // (not on the first look at it: he has to have been stood there waiting)
    last = 30;
    EXPECT_EQ(low.Ask(1, last, 0).mKind, GoToTask::FallerCall::eWait);
    // (nor from two cells off: his box is further from it than a cell)
    last = 30;
    EXPECT_FALSE(low.Ask(2, last, 5).mAllButDown);
    // Higher up, with more frames left than that: he would be under it as it lands
    last = 30;
    CrateFloor high(60, 0);
    call = high.Ask(1, last, 5);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eWait);
    EXPECT_GT(call.mLeft + 5, call.mEnters);
    // (a box not read from the game says nothing)
    last = 30;
    low.mWorld.mFallers[0].mBoxX1 = 0;
    low.mWorld.mFallers[0].mBoxX2 = 0;
    EXPECT_FALSE(low.Ask(1, last, 5).mAllButDown);
}

TEST(BotFallers, HeGoesAsItSmashesAndWaitsForNothingFromUnderOne)
{
    // It had 3 frames left and now has all its round again: smashed
    CrateFloor room(0, 30);
    s32 last = 3;
    GoToTask::FallerCall call = room.Ask(1, last, 5);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    EXPECT_TRUE(call.mSmashed);
    EXPECT_FALSE(call.mAllButDown);
    // (counting down as before it is no smash)
    last = call.mLeft + 1;
    EXPECT_EQ(room.Ask(1, last, 5).mKind, GoToTask::FallerCall::eWait);
    // Under it (at the lever's cell, on the way back out): go, whatever it has left
    const s32 x = room.mLeverX;
    const s32 from = room.mNav.NodeAt(x, 160, true, 2);
    std::vector<s32> path;
    ASSERT_TRUE(room.mNav.FindPath(from, room.mNav.NodeAt(x + 3 * room.mStep, 160, true, 2), nullptr, path));
    last = -1;
    call = GoToTask::Faller(room.mNav, room.mWorld, path, from, x - 7, x + 6, true, last, 0);
    EXPECT_TRUE(call.mUnder);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    // (and whatever else falls on the way out: the next crates along are not stood for under these)
    RockAt next = room.mWorld.mFallers[0];
    next.mX = x + 2 * room.mStep + 4;
    room.mWorld.mFallers.push_back(next);
    last = -1;
    call = GoToTask::Faller(room.mNav, room.mWorld, path, from, x - 7, x + 6, true, last, 0);
    EXPECT_TRUE(call.mUnder);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    room.mWorld.mFallers.pop_back();
    // (two cells from it he is not under it)
    last = -1;
    EXPECT_FALSE(room.Ask(2, last, 0).mUnder);
}

TEST(BotHurry, FeedSlogsRunLastsForEveryBoneLying)
{
    EXPECT_EQ(FeedSlogsTask::RunFrames(60, 1, false), 60);
    EXPECT_EQ(FeedSlogsTask::RunFrames(60, 2, false), 120);
    EXPECT_EQ(FeedSlogsTask::RunFrames(60, 0, false), 60);
    EXPECT_EQ(FeedSlogsTask::RunFrames(10, 1, false), 30);
    EXPECT_EQ(FeedSlogsTask::RunFrames(60, 3, true), 200);
    const s32 f = 1000;
    const s32 until = GoToTask::HurryUntil(f, FeedSlogsTask::RunFrames(60, 2, false));
    EXPECT_TRUE(GoToTask::HurryOn(f + 119, until, 5002, 5002));
    EXPECT_FALSE(GoToTask::HurryOn(f + 120, until, 5002, 5002));
}

TEST(BotHurry, SpareBoneIsThrownFromTheUseCell)
{
    EXPECT_TRUE(::Bot::Bot::SpareBoneWaits(1, true, true, false));
    EXPECT_FALSE(::Bot::Bot::SpareBoneWaits(0, true, true, false));
    EXPECT_FALSE(::Bot::Bot::SpareBoneWaits(1, false, true, false));
    EXPECT_FALSE(::Bot::Bot::SpareBoneWaits(1, true, false, false));
    EXPECT_FALSE(::Bot::Bot::SpareBoneWaits(1, true, true, true));
}

TEST(BotHurry, AHurryLastsAFewSecondsAtMostAndEndsWithThePathItWasAskedIn)
{
    EXPECT_EQ(GoToTask::HurryUntil(1000, 60), 1060);
    // (a Slog's eating time of three hundred is not three hundred frames of running)
    EXPECT_EQ(GoToTask::HurryUntil(1000, 300), 1200);
    EXPECT_TRUE(GoToTask::HurryOn(1100, 1200, 5002, 5002));
    EXPECT_FALSE(GoToTask::HurryOn(1200, 1200, 5002, 5002));
    EXPECT_FALSE(GoToTask::HurryOn(1100, 1200, 5002, 5003));
}

TEST(BotZ, ASligAsleepInTheBackgroundIsNotWatched)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SligAt slig;
    slig.mX = 200;
    slig.mY = 180;
    slig.mZShoot = true;
    world.mSligs.push_back(slig);
    EXPECT_TRUE(GoToTask::ZShooterAbout(g, world, 100, 200));
    // (on its screen only)
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 500, 200));
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
    world.mSligs[0].mAsleep = false;
    world.mSligs[0].mPossessed = true;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
    world.mSligs[0].mPossessed = false;
    world.mSligs[0].mZShoot = false;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
}

TEST(BotHop, TheHopDownToASligsLevelIsOnABackItHasJustTurned)
{
    // Never seen to face where he lands: its back may have been turned for long already
    s32 faced = -1;
    EXPECT_FALSE(GoToTask::HopOnBack(false, 100, faced));
    EXPECT_FALSE(GoToTask::HopOnBack(false, 5, faced));
    // It faces there: not now, and that is remembered
    EXPECT_FALSE(GoToTask::HopOnBack(true, 110, faced));
    EXPECT_EQ(faced, 110);
    // It has turned: now
    EXPECT_TRUE(GoToTask::HopOnBack(false, 112, faced));
    EXPECT_TRUE(GoToTask::HopOnBack(false, 118, faced));
    // (too long ago: it turns back before he is down and away)
    EXPECT_FALSE(GoToTask::HopOnBack(false, 119, faced));
    EXPECT_EQ(faced, 110);
}

TEST(BotClearSlig, AShotStopsAtTheEdgeOfTheScreenShown)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    NavGraph g;
    g.Build(in);
    SligAt me;
    me.mX = 100;
    me.mY = 200;
    EXPECT_TRUE(ClearSligTask::ShotReaches(g, me, 350));
    EXPECT_FALSE(ClearSligTask::ShotReaches(g, me, 400));
    me.mX = 380;
    EXPECT_TRUE(ClearSligTask::ShotReaches(g, me, 400));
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

TEST(BotSlogs, AStretchWithNoLedgeOverItIsThrownAtFromItsOwnFloor)
{
    // The two-screen floor with nothing over it: the bone goes in from the floor, short of the stretch
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    NavFeature stretch = Feature(FeatureKind::eDanger, 0, 140, 374, 206);
    stretch.mA = 1;
    stretch.mId = 7;
    stretch.mSwitch = World::HazardSwitch(7);
    in.mFeatures.push_back(stretch);
    NavGraph g;
    g.Build(in);
    World world = PenWorld();
    world.mEntities[0].mInputs[4] = 200;
    world.mEntities[0].mY1 = 180;
    world.mEntities[0].mY2 = 200;
    world.mRocks = 2;
    const s32 abe = g.NodeAt(600, 200, false);
    ASSERT_GE(abe, 0);
    const Domain domain = Domain::Build(g, world, abe, nullptr);
    const Goap::Action* level = ActionNamed(domain, "Throw a bone to the Slogs at 0..374");
    ASSERT_NE(level, nullptr) << domain.Text();
    EXPECT_TRUE(Gives(*level, Key::Switch(World::HazardSwitch(7)), 1));
    const NavNode& from = g.Nodes()[domain.mSteps[level->mTag].mEdge];
    EXPECT_EQ(from.mY, 200);
    EXPECT_GT(from.mX, 374);
    // (with a ledge over the floor there is none: AStretchComeOntoAlongTheFloor..., thrown away from there instead)
}

TEST(BotFallers, WhatFallsComesDownAsFarAsTheFirstFloorUnderItAndTheHoistUpThereIsWaitedForFromUnderThatFloor)
{
    // The crate lands on the ledge at 110: the floor at 160 under it is walked whatever it does
    const CrateFloor room(0, 20, true);
    s32 last = -1;
    GoToTask::FallerCall call = room.Ask(3, last, 0);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eGo);
    EXPECT_FALSE(call.mUnder);
    // Stood under the ledge at the hoist he is not under it, and the hoist up is waited for: it takes him to
    // where it lands
    const s32 from = room.mNav.NodeAt(room.mLeverX, 160, true, 2);
    const s32 top = room.mNav.NodeAt(room.mLeverX, 110, true, 2);
    ASSERT_GE(top, 0);
    const NavEdge* up = FindEdge(room.mNav, from, top, EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    const std::vector<s32> path = {static_cast<s32>(up - room.mNav.Edges().data())};
    last = -1;
    call = GoToTask::Faller(room.mNav, room.mWorld, path, from, room.mLeverX - 7, room.mLeverX + 6, true, last, 0);
    EXPECT_FALSE(call.mUnder);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eWait);
    // (not as it smashes: pulled up from then he is under the next one)
    last = 2;
    CrateFloor again(0, 30, true);
    call = GoToTask::Faller(again.mNav, again.mWorld, path, from, room.mLeverX - 7, room.mLeverX + 6, true, last, 4);
    EXPECT_EQ(call.mKind, GoToTask::FallerCall::eWait);
    // Gone up so as to hang from the ledge just after it is down: with 8 to 14 frames left of its fall
    const auto goes = [&](s32 fallIn)
    {
        CrateFloor at(0, fallIn, true);
        s32 l = -1;
        const GoToTask::FallerCall c = GoToTask::Faller(at.mNav, at.mWorld, path, from, room.mLeverX - 7, room.mLeverX + 6, true, l, 4);
        return c.mKind == GoToTask::FallerCall::eGo ? c.mLeft : -1;
    };
    s32 first = -1;
    s32 lastGo = -1;
    for (s32 in = 30; in >= 0; in--)
    {
        const s32 left = goes(in);
        if (left >= 0)
        {
            first = first < 0 ? left : first;
            lastGo = left;
        }
    }
    // (it is ten frames from the ceiling to the ledge)
    EXPECT_EQ(first, 14);
    EXPECT_EQ(lastGo, 10);
    // (half way down already is too late for this one)
    CrateFloor late(80, 0, true);
    last = -1;
    EXPECT_EQ(GoToTask::Faller(late.mNav, late.mWorld, path, from, room.mLeverX - 7, room.mLeverX + 6, true, last, 4).mKind, GoToTask::FallerCall::eWait);
    // On the ledge he is under it
    std::vector<s32> along;
    ASSERT_TRUE(room.mNav.FindPath(top, room.mNav.NodeAt(room.mLeverX + 2 * room.mStep, 110, true, 2), nullptr, along));
    last = -1;
    EXPECT_TRUE(GoToTask::Faller(room.mNav, room.mWorld, along, top, room.mLeverX - 7, room.mLeverX + 6, true, last, 0).mUnder);
}

TEST(BotFallers, NoWalkGoesInUnderOneThatIsBackBeforeHeIsThrough)
{
    // The 9-wide crate and his box at a walk: some 19 frames through under it
    CrateFloor room(0, 5);
    const NavNode& under = room.mNav.Nodes()[room.mNav.NodeAt(room.mLeverX, 160, true, 2)];
    const NavNode& beside = room.mNav.Nodes()[room.mNav.NodeAt(room.mLeverX + room.mStep, 160, true, 2)];
    // (how often it falls not known: nothing said)
    EXPECT_FALSE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    // Every 15 frames (and three of its fall): no
    room.mWorld.mFallers[0].mEvery = 15;
    EXPECT_TRUE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    EXPECT_FALSE(Domain::TooFastToWalk(room.mNav, room.mWorld, beside));
    // (on its way down, nearly at the floor, it is no less so)
    room.mWorld.mFallers[0].mY = 140;
    EXPECT_TRUE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    room.mWorld.mFallers[0].mY = 160;
    EXPECT_TRUE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    room.mWorld.mFallers[0].mY = 0;
    // Every 23, as over the lever of that path's first screen: walked
    room.mWorld.mFallers[0].mEvery = 23;
    EXPECT_FALSE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    // (one that is not set going, or that lands on a ledge over the cell, is nothing)
    room.mWorld.mFallers[0].mEvery = 15;
    room.mWorld.mFallers[0].mFallIn = -1;
    EXPECT_FALSE(Domain::TooFastToWalk(room.mNav, room.mWorld, under));
    CrateFloor ledge(0, 5, true);
    ledge.mWorld.mFallers[0].mEvery = 15;
    EXPECT_FALSE(Domain::TooFastToWalk(ledge.mNav, ledge.mWorld, ledge.mNav.Nodes()[ledge.mNav.NodeAt(ledge.mLeverX, 160, true, 2)]));
    EXPECT_TRUE(Domain::TooFastToWalk(ledge.mNav, ledge.mWorld, ledge.mNav.Nodes()[ledge.mNav.NodeAt(ledge.mLeverX, 110, true, 2)]));
}

TEST(BotNav, AFallOfExactlyNinetyAtHalfScaleIsNoWayDownAndOneOfExactlyAHundredAndEightyAtFullScaleIs)
{
    const auto falls = [](s32 lowY, s32 type)
    {
        NavInput in;
        in.mLines.push_back(Line(100, 60, 200, 60, type));
        in.mLines.push_back(Line(0, lowY, 300, lowY, type));
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eFall && g.Nodes()[e.mFrom].mY == 60 && g.Nodes()[e.mTo].mY == lowY)
            {
                return true;
            }
        }
        return false;
    };
    // Half scale (measured in Bonewerkz' path 3)
    EXPECT_TRUE(falls(149, 4));
    EXPECT_FALSE(falls(150, 4));
    EXPECT_FALSE(falls(170, 4));
    // Full scale (measured in Necrum's path 3)
    EXPECT_TRUE(falls(240, 0));
    EXPECT_FALSE(falls(241, 0));
}

TEST(BotFallers, OneTooFastToWalkUnderIsHoppedOverFromACellClearOfIt)
{
    CrateFloor room(0, 5);
    room.mWorld.mFallers[0].mEvery = 15;
    const auto way = [&room](s32 fromCells, s32 toCells)
    {
        std::vector<s32> path;
        EXPECT_TRUE(room.mNav.FindPath(room.mNav.NodeAt(room.mLeverX + fromCells * room.mStep, 160, true, 2), room.mNav.NodeAt(room.mLeverX + toCells * room.mStep, 160, true, 2), nullptr, path));
        return path;
    };
    // The crate is over the lever's cell and the one left of it: from a cell right of them to two cells left
    EXPECT_TRUE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, -2)));
    EXPECT_TRUE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, -5)));
    // (not from further off: the hop would come down under it)
    EXPECT_FALSE(GoToTask::HopsOver(room.mNav, room.mWorld, way(2, -2)));
    // (nor on a way that stops under it, or goes the other way)
    EXPECT_FALSE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, -1)));
    EXPECT_FALSE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, 5)));
    // A walk from further off stops at the cell the hop is from, and not once there
    EXPECT_EQ(GoToTask::StopBefore(room.mNav, room.mWorld, way(4, -5)), room.mLeverX + room.mStep);
    EXPECT_EQ(GoToTask::StopBefore(room.mNav, room.mWorld, way(1, -5)), -1);
    EXPECT_EQ(GoToTask::StopBefore(room.mNav, room.mWorld, way(4, 2)), -1);
    // One slow enough to walk under is walked under
    room.mWorld.mFallers[0].mEvery = 23;
    EXPECT_FALSE(GoToTask::HopsOver(room.mNav, room.mWorld, way(1, -2)));
    EXPECT_EQ(GoToTask::StopBefore(room.mNav, room.mWorld, way(4, -5)), -1);
}

TEST(BotFallers, AWayThatEndsUnderOneTooFastOrJumpsTwoAtOnceIsBarred)
{
    CrateFloor room(0, 5);
    room.mWorld.mFallers[0].mEvery = 15;
    NavEdge e;
    e.mKind = EdgeKind::eFall;
    e.mFrom = room.mNav.NodeAt(room.mLeverX + 3 * room.mStep, 160, true, 2);
    e.mTo = room.mNav.NodeAt(room.mLeverX, 160, true, 2);
    EXPECT_TRUE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // (a walk in under it from a clear cell is not barred where there is a clear cell three on: it is hopped over
    // from there, GoToTask::HopsOver)
    e.mKind = EdgeKind::eWalk;
    e.mFrom = room.mNav.NodeAt(room.mLeverX + room.mStep, 160, true, 2);
    e.mTo = room.mNav.NodeAt(room.mLeverX, 160, true, 2);
    EXPECT_FALSE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // (where the floor ends under it there is none, and the walk in is barred)
    {
        NavInput in;
        in.mLines.push_back(Line(room.mLeverX - room.mStep - room.mStep / 2, 160, 400, 160, 4));
        NavGraph ends;
        ends.Build(in);
        NavEdge walk;
        walk.mKind = EdgeKind::eWalk;
        walk.mFrom = ends.NodeAt(room.mLeverX + room.mStep, 160, true, 2);
        walk.mTo = ends.NodeAt(room.mLeverX, 160, true, 2);
        ASSERT_GE(walk.mFrom, 0);
        ASSERT_GE(walk.mTo, 0);
        EXPECT_TRUE(Domain::FallersBar(ends, room.mWorld, walk));
    }
    e.mKind = EdgeKind::eFall;
    e.mFrom = room.mNav.NodeAt(room.mLeverX + 3 * room.mStep, 160, true, 2);
    // A hop over the one is the way
    e.mKind = EdgeKind::eHop;
    e.mFrom = room.mNav.NodeAt(room.mLeverX + room.mStep, 160, true, 2);
    e.mTo = room.mNav.NodeAt(room.mLeverX - 2 * room.mStep, 160, true, 2);
    EXPECT_FALSE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // A jump over two is not
    RockAt second = room.mWorld.mFallers[0];
    second.mX -= 4 * room.mStep;
    second.mBoxX1 -= 4 * room.mStep;
    second.mBoxX2 -= 4 * room.mStep;
    room.mWorld.mFallers.push_back(second);
    e.mKind = EdgeKind::eRunJump;
    e.mTo = room.mNav.NodeAt(room.mLeverX - 7 * room.mStep, 160, true, 2);
    EXPECT_TRUE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // (whatever they are doing just now: one of them down past his floor is still one jumped over)
    room.mWorld.mFallers[1].mY = 190;
    EXPECT_TRUE(Domain::FallersBar(room.mNav, room.mWorld, e));
    room.mWorld.mFallers[1].mY = 0;
    // (walked, that stretch is not a jump: only where it ends counts)
    e.mKind = EdgeKind::eWalk;
    EXPECT_FALSE(Domain::FallersBar(room.mNav, room.mWorld, e));
    // The same from the map alone, their screen not shown: what is planned from a screen off knows of them
    room.mWorld.mFallersAt = room.mWorld.mFallers;
    room.mWorld.mFallers.clear();
    e.mKind = EdgeKind::eRunJump;
    EXPECT_TRUE(Domain::FallersBar(room.mNav, room.mWorld, e));
    EXPECT_EQ(room.mWorld.FallersKnown().size(), 2u);
    // (one that is there now is not counted twice)
    room.mWorld.mFallers.push_back(room.mWorld.mFallersAt[0]);
    EXPECT_EQ(room.mWorld.FallersKnown().size(), 2u);
    // (nothing falls: nothing barred)
    room.mWorld.mFallersAt.clear();
    room.mWorld.mFallers.clear();
    EXPECT_FALSE(Domain::FallersBar(room.mNav, room.mWorld, e));
}

TEST(BotNav, ALedgeAcrossAGapIsNotHoppedAtWhereHeIsUnderItsFloorByThenAndThatFloorHasAWallForAFace)
{
    // Bonewerkz' path 3 at half scale, the left lift's shaft: a floor that ends at 1927 with its ledge marked, a
    // gap of three cells, and the floor at 379 that begins at 1966. From its first cell the ledge is 4 cells off.
    const auto hops = [](bool wall, s32 leftY)
    {
        NavInput in;
        in.mLines.push_back(Line(1800, leftY, 1927, leftY, 4));
        in.mLines.push_back(Line(1966, 379, 2147, 379, 4));
        in.mLines.push_back(Line(1700, 560, 2200, 560, 4));
        if (wall)
        {
            in.mLines.push_back(Line(1927, leftY, 1927, 560, 5));
        }
        NavFeature edge = Feature(FeatureKind::eEdge, 1914, leftY, 1927, leftY + 12);
        edge.mHalf = true;
        edge.mA = 1;
        edge.mDir = 0;
        in.mFeatures.push_back(edge);
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop && g.Nodes()[e.mFrom].mY == 379 && g.Nodes()[e.mTo].mY == leftY && g.Nodes()[e.mTo].mX < 1927)
            {
                return true;
            }
        }
        return false;
    };
    // No wall under the ledge: caught as he drops
    EXPECT_TRUE(hops(false, 380));
    // A wall for its face: he is up against it under the ledge
    EXPECT_FALSE(hops(true, 380));
    // (a ledge that much lower than his floor he is still over when he gets there)
    EXPECT_TRUE(hops(true, 420));
}

TEST(BotNav, ARunningJumpOverALiftsShaftTakesItsRunUpOverATrapDoorThatIsShut)
{
    // Bonewerkz' path 3: the floor at 379 from the shaft's side at 1966 to 2005, the trap door from 2006 to 2030
    // at 380, the left lift's bottom stop in the shaft (1927..1966), and the floor at 380 on its far side.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1890, 380, 1927, 380, 4));
    in.mLines.push_back(Line(1966, 379, 2005, 379, 4));
    in.mLines.push_back(Line(2031, 380, 2147, 380, 4));
    in.mLines.push_back(Line(1800, 560, 2200, 560, 4));
    NavFeature stop = Feature(FeatureKind::eLiftStop, 1927, 379, 1966, 390);
    stop.mHalf = true;
    stop.mId = 6;
    in.mFeatures.push_back(stop);
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 2006, 380, 2030, 390);
    trap.mHalf = true;
    trap.mSwitch = 231;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 land = g.NodeAt(1920, 380, true, 4);
    ASSERT_GE(land, 0);
    bool jump = false;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::eRunJump && e.mTo == land && e.mLeft)
        {
            jump = true;
            // (from on the trap door, off the floor's last cell, over the lift's shaft)
            EXPECT_GT(g.Nodes()[e.mFrom].mX, 2005);
            EXPECT_EQ(e.mX, g.Nodes()[g.NodeAt(1972, 379, true, 4)].mX);
            EXPECT_GE(e.mShaft, 0);
        }
    }
    EXPECT_TRUE(jump);
}

TEST(BotNav, AHopDownIsNotOntoTheLastPixelsOfAFloorThatEndsThere)
{
    // Bonewerkz' path 3 at half scale: off 2503,61 to the right, at the floor at 99 below
    const auto hops = [](s32 floorEnd)
    {
        NavInput in;
        in.mLines.push_back(Line(2341, 61, 2512, 61, 4));
        in.mLines.push_back(Line(2496, 99, floorEnd, 99, 4));
        in.mLines.push_back(Line(2400, 300, 2700, 300, 4));
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop && !e.mLeft && g.Nodes()[e.mFrom].mY == 61 && g.Nodes()[e.mTo].mY == 99)
            {
                return true;
            }
        }
        return false;
    };
    // The floor goes on past where he comes down: hopped
    EXPECT_TRUE(hops(2600));
    // It ends at 2549, where he comes down: not
    EXPECT_FALSE(hops(2549));
}

TEST(BotNav, AHoistUpFromUnderADrillThatGoesByOverheadIsAWayAndOneFromUnderACeilingIsNot)
{
    // Bonewerkz' path 4: the floor at 1239, the ledge at 1140 over its right end, a hoist up to it, and a drill
    // that goes along 500..651 at 1160..1184, next to the hoist's cell
    const auto up = [](bool drill, bool ceiling)
    {
        NavInput in;
        in.mIsAe = true;
        in.mLines.push_back(Line(479, 1239, 747, 1239, 0));
        in.mLines.push_back(Line(650, 1140, 750, 1140, 0));
        if (ceiling)
        {
            in.mLines.push_back(Line(600, 1210, 750, 1210, 3));
        }
        NavFeature hoist = Feature(FeatureKind::eHoist, 650, 1140, 674, 1240);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        if (drill)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eSweep, 500, 1160, 651, 1184));
        }
        NavGraph g;
        g.Build(in);
        const s32 foot = g.NodeAt(662, 1239, false, 4);
        const s32 top = g.NodeAt(662, 1140, false, 4);
        EXPECT_GE(foot, 0);
        EXPECT_GE(top, 0);
        if (drill && !ceiling)
        {
            EXPECT_TRUE(g.Nodes()[foot].mLow);
            EXPECT_GE(g.Nodes()[foot].mSweepHigh, 0);
        }
        return FindEdge(g, foot, top, EdgeKind::eHoistUp) != nullptr;
    };
    EXPECT_TRUE(up(false, false));
    EXPECT_TRUE(up(true, false));
    EXPECT_FALSE(up(false, true));
    EXPECT_FALSE(up(true, true));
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

TEST(BotNav, AHoistMarkedShortOfTheFloorIsCaughtByARunningJumpAndNotClimbedFromAStand)
{
    // Bonewerkz' first boiler: the floor at 1760, the ledge at 1660 from 2202, its hoist marked 1663..1743
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1441, 1760, 3000, 1760, 0));
    in.mLines.push_back(Line(2202, 1660, 2502, 1660, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 2200, 1663, 2224, 1743);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(2212, 1660, false, 4);
    const s32 under = g.NodeAt(2212, 1760, false, 4);
    ASSERT_GE(top, 0);
    ASSERT_GE(under, 0);
    EXPECT_EQ(FindEdge(g, under, top, EdgeKind::eHoistUp), nullptr);
    bool jump = false;
    for (const NavEdge& e : g.Edges())
    {
        jump = jump || (e.mKind == EdgeKind::eRunJump && e.mTo == top && !e.mLeft && g.Nodes()[e.mFrom].mY == 1760);
    }
    EXPECT_TRUE(jump);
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

TEST(BotSlogs, HungFromAPlatformASlogIsOnHeStaysHungUntilItIsDownOffIt)
{
    // Bonewerkz' boilers 3 and 4: hung at 1587,1141, a Slog asleep on the next platform at 1650,1120
    World world;
    SlogAt slog;
    slog.mX = 1650;
    slog.mY = 1120;
    slog.mAsleep = true;
    world.mSlogs.push_back(slog);
    // Asleep by it: given the time to wake, and no longer
    EXPECT_TRUE(GoToTask::HungBySlog(world, 1587, 1141, false, 0));
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 30));
    // (one asleep further off, or on a floor well under, is nothing)
    world.mSlogs[0].mX = 1775;
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 0));
    world.mSlogs[0].mX = 1650;
    world.mSlogs[0].mY = 1240;
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 0));
    // Awake and on his platform, or in the air just off it: hung
    world.mSlogs[0].mAsleep = false;
    world.mSlogs[0].mX = 1553;
    world.mSlogs[0].mY = 1141;
    EXPECT_TRUE(GoToTask::HungBySlog(world, 1587, 1141, false, 60));
    world.mSlogs[0].mX = 1611;
    world.mSlogs[0].mY = 1143;
    EXPECT_TRUE(GoToTask::HungBySlog(world, 1587, 1141, false, 60));
    // Down off it: up
    world.mSlogs[0].mX = 1645;
    world.mSlogs[0].mY = 1179;
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 60));
    world.mSlogs[0].mY = 1240;
    EXPECT_FALSE(GoToTask::HungBySlog(world, 1587, 1141, false, 60));
}

TEST(BotNav, ARunningJumpUpAHoistWithTwoCellsOfRunUpWhereTheFloorEndsThere)
{
    // Bonewerkz' boilers 3 and 4: the ledge at 960 from 1650 to 1725, the ledge at 860 beyond the gap with its
    // hoist marked 860..945 at 1575..1599
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1650, 960, 1725, 960, 0));
    in.mLines.push_back(Line(1525, 860, 1600, 860, 0));
    in.mLines.push_back(Line(1125, 1240, 1872, 1240, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1575, 860, 1599, 945);
    hoist.mDir = 0;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1712, 960, false, 4);
    const s32 top = g.NodeAt(1587, 860, false, 4);
    ASSERT_GE(from, 0);
    ASSERT_GE(top, 0);
    const NavEdge* jump = FindEdge(g, from, top, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr);
    // (off the ledge's last cell, two on from where he stands)
    EXPECT_EQ(jump->mX, g.Nodes()[g.NodeAt(1662, 960, false, 4)].mX);
    EXPECT_TRUE(jump->mLeft);
}

TEST(BotSlogs, AZoneThatSetsSlogsOnHimIsGoneThroughAtARunAwayFromThem)
{
    World world = PenWorld();
    world.mEntities[0].mInputs[5] = 23;
    // (the Slog of the stretch is at 112, on the floor at 100)
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 23, 300, 100), 1);
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 23, 50, 100), -1);
    // (another switch's zone, or Slogs on another floor, or ones that are gone: walked into as ever)
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 24, 300, 100), 0);
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 23, 300, 300), 0);
    world.mEntities[0].mGone = true;
    EXPECT_EQ(SwitchZoneTask::SetsSlogsOn(world, 23, 300, 100), 0);
}

TEST(BotNav, ARunningJumpOffAFloorsEndDownToAFloorUnderItIsThereAndDear)
{
    // Bonewerkz' Executive Office: the platform at 100 that ends at 1775, the floor at 200 under and past it
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1625, 100, 1775, 100, 0));
    in.mLines.push_back(Line(375, 200, 2600, 200, 0));
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1687, 100, false, 4);
    const s32 land = g.NodeAt(1887, 200, false, 4);
    ASSERT_GE(from, 0);
    ASSERT_GE(land, 0);
    const NavEdge* jump = FindEdge(g, from, land, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr);
    // (off the platform's last cell, three cells of run-up before it)
    EXPECT_EQ(jump->mX, g.Nodes()[g.NodeAt(1762, 100, false, 4)].mX);
    EXPECT_FALSE(jump->mLeft);
    // (dear: the hop off the same end is what a way is found by when there is time)
    EXPECT_EQ(jump->mCost, NavGraph::kRunDownCost);
    const NavEdge* hop = FindEdge(g, g.NodeAt(1762, 100, false, 4), g.NodeAt(1862, 200, false, 4), EdgeKind::eHop);
    ASSERT_NE(hop, nullptr);
    EXPECT_LT(hop->mCost, 1000);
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

TEST(BotGlukkon, ItsWayGoesDownALiftASligWorksForItFromACellThatIsNotTheMiddle)
{
    // (Slig.cpp: told "Do it" in the middle of a lift, a Slig works it. The Glukkon rides beside it.)
    NavGraph g;
    g.Build(GlukkonLiftRoom());
    std::vector<s32> nodes;
    std::vector<bool> hops;
    std::vector<bool> lifts;
    ASSERT_TRUE(Domain::GlukkonWayTo(g, World(), 37, 100, false, 307, 317, 400, nullptr, &nodes, &hops, &lifts));
    ASSERT_EQ(nodes.size(), lifts.size());
    s32 rides = 0;
    for (std::size_t i = 1; i < nodes.size(); i++)
    {
        if (lifts[i])
        {
            rides++;
            EXPECT_EQ(g.Nodes()[nodes[i - 1]].mY, 100);
            EXPECT_EQ(g.Nodes()[nodes[i]].mY, 400);
            EXPECT_NE(g.Nodes()[nodes[i - 1]].mX, 137);
            EXPECT_EQ(g.Nodes()[nodes[i - 1]].mX, g.Nodes()[nodes[i]].mX);
        }
    }
    EXPECT_EQ(rides, 1);
    // (from the middle of the platform, which is the Slig's, it steps aside first)
    nodes.clear();
    hops.clear();
    lifts.clear();
    ASSERT_TRUE(Domain::GlukkonWayTo(g, World(), 137, 100, false, 307, 317, 400, nullptr, &nodes, &hops, &lifts));
    ASSERT_GE(lifts.size(), 2u);
    EXPECT_FALSE(lifts[1]);
    EXPECT_EQ(g.Nodes()[nodes[1]].mY, 100);
}

TEST(BotGlukkon, ItDoesNotWalkOntoALiftsStopWhereTheLiftIsNot)
{
    // The lift starts at the top: from the floor below there is nothing to stand on at its lower stop
    NavGraph g;
    g.Build(GlukkonLiftRoom());
    EXPECT_FALSE(Domain::GlukkonWayTo(g, World(), 312, 400, false, 30, 40, 100));
    // (with the lift down there, it is walked onto and ridden up)
    World world;
    world.mLifts.push_back({100, 176, 400});
    EXPECT_TRUE(Domain::GlukkonWayTo(g, world, 312, 400, false, 30, 40, 100));
    // (and then the upper stop is the one with no lift at it)
    EXPECT_FALSE(Domain::GlukkonWayTo(g, world, 37, 100, false, 307, 317, 400));
}

TEST(BotGlukkon, ItDoesNotGoIntoACellADrillIsIn)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 300, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SweepAt drill;
    drill.mX1 = 100;
    drill.mX2 = 124;
    drill.mY1 = 60;
    drill.mY2 = 100;
    drill.mOffset = 100 * 256;
    drill.mTravel = 200 * 256;
    drill.mPhase = 1;
    world.mSweeps.push_back(drill);
    EXPECT_FALSE(Domain::GlukkonWayTo(g, world, 37, 100, false, 232, 242, 100));
    // (one that is parked is no bar, nor one well over its head)
    world.mSweeps[0].mPhase = 0;
    world.mSweeps[0].mWillStart = false;
    EXPECT_TRUE(Domain::GlukkonWayTo(g, world, 37, 100, false, 232, 242, 100));
    // (parked, whether or not it would start again: what it is going to do is the lever's to say)
    world.mSweeps[0].mWillStart = true;
    world.mSweeps[0].mSpeed = 256;
    world.mSweeps[0].mVertical = true;
    EXPECT_TRUE(Domain::GlukkonWayTo(g, world, 37, 100, false, 232, 242, 100));
    world.mSweeps[0].mSpeed = 0;
    world.mSweeps[0].mVertical = false;
    world.mSweeps[0].mPhase = 1;
    world.mSweeps[0].mY1 = 0;
    world.mSweeps[0].mY2 = 40;
    EXPECT_TRUE(Domain::GlukkonWayTo(g, world, 37, 100, false, 232, 242, 100));
}

TEST(BotNav, AWellWhoseSwitchIsTheOneAlwaysOnIsAWayOutWhereItLeadsWithItOn)
{
    // (Bonewerkz' Executive Office: the well out of it has switch 1)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature well = Feature(FeatureKind::eWellExpress, 100, 76, 124, 100);
    well.mSwitch = 1;
    well.mOnDestPath = 4;
    well.mOnDestCamera = 1;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    ASSERT_EQ(g.Exits().size(), 1u);
    EXPECT_EQ(g.Input().mFeatures[g.Exits()[0].mFeature].mKind, FeatureKind::eWellExpress);
    in.mFeatures[0].mOnDestPath = -1;
    NavGraph stays;
    stays.Build(in);
    EXPECT_TRUE(stays.Exits().empty());
}

TEST(BotNav, ATransitionToAScreenOfThisPathPutsHimOnThatScreenAndIsNoWayOut)
{
    // (Bonewerkz' Executive Office, measured: rolled into at 1862, he was at 2262 the frame after: as far into
    // the screen it names as he was into the one he left)
    NavGraph g;
    g.Build(HiddenPassage());
    EXPECT_TRUE(g.Exits().empty());
    const s32 last = g.NodeAt(362, 100, false);
    const s32 in = g.NodeAt(387, 100, false);
    const s32 beyond = g.NodeAt(762, 100, false);
    ASSERT_GE(last, 0);
    ASSERT_GE(in, 0);
    ASSERT_GE(beyond, 0);
    EXPECT_TRUE(HasEdge(g, last, beyond, EdgeKind::eWalk));
    EXPECT_FALSE(HasEdge(g, last, in, EdgeKind::eWalk));
    // (and back: from the first cell of that screen into the box at the other end of the passage)
    EXPECT_TRUE(HasEdge(g, beyond, last, EdgeKind::eWalk));
    // (a step from one cell of the box to the next is as it was: he is gone by then)
    EXPECT_TRUE(HasEdge(g, in, g.NodeAt(412, 100, false), EdgeKind::eWalk));
    // (a step within a screen is as it was)
    EXPECT_TRUE(HasEdge(g, g.NodeAt(337, 100, false), last, EdgeKind::eWalk));
}

TEST(BotNav, ATransitionThatLeadsToAnotherPathIsStillAWayOut)
{
    NavInput in = HiddenPassage();
    in.mFeatures[0].mDestPath = 3;
    in.mFeatures[0].mDestLevel = 2;
    NavGraph g;
    g.Build(in);
    EXPECT_FALSE(g.Exits().empty());
    EXPECT_TRUE(HasEdge(g, g.NodeAt(362, 100, false), g.NodeAt(387, 100, false), EdgeKind::eWalk));
}

TEST(BotNav, ADoorThatNamesThisVeryPathOfAnotherLevelIsADoorOfThisPath)
{
    // (a level that ends in another's paths. Bonewerkz' Executive Office: the door Abe comes out of names
    // Bonewerkz' path 9, which is the one he is in; gone into as a way out, it led back to the hand panel.)
    NavGraph g;
    g.Build(TwinLevelDoors(9));
    EXPECT_TRUE(g.Exits().empty());
    EXPECT_TRUE(HasEdge(g, g.NodeAt(362, 100, false), g.NodeAt(62, 300, false), EdgeKind::eDoor));
    // (of any other path it is the way out it says it is)
    NavGraph other;
    other.Build(TwinLevelDoors(3));
    ASSERT_EQ(other.Exits().size(), 1u);
    EXPECT_FALSE(HasEdge(other, other.NodeAt(362, 100, false), other.NodeAt(62, 300, false), EdgeKind::eDoor));
}

TEST(BotSlogs, ADrillOverSlogsAsleepStandsForThemUntilTheyAreDead)
{
    World world = DrilledSlogWorld();
    const Entity& drill = world.mEntities[1];
    EXPECT_EQ(world.SlogsAsleepUnder(drill), 1);
    EXPECT_EQ(world.Switch(World::HazardSwitch(drill.mId)), 0);
    // (one a cell and more to the side of it is not under it, nor one on another floor)
    world.mSlogsAsleepAt[0].mX = 350;
    EXPECT_EQ(world.SlogsAsleepUnder(drill), 0);
    world.mSlogsAsleepAt[0].mX = 312;
    world.mSlogsAsleepAt[0].mY = 300;
    EXPECT_EQ(world.SlogsAsleepUnder(drill), 0);
    world.mSlogsAsleepAt[0].mY = 100;
    world.mSlogsAsleepGone[0] = true;
    EXPECT_EQ(world.SlogsAsleepUnder(drill), 0);
    EXPECT_EQ(world.Switch(World::HazardSwitch(drill.mId)), 1);
}

TEST(BotSlogs, TheLeverOfDrillsOverSlogsAsleepIsPulledTwiceToBeRidOfThem)
{
    // ("Stand beside the lever and pull it twice, once to drill the Slogs and once to turn the drills back off.")
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavGraph g;
    g.Build(in);
    World world = DrilledSlogWorld();
    const auto drillAction = [&](const Domain& d) -> const Goap::Action*
    {
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.compare(0, 15, "Drill the Slogs") == 0)
            {
                return &a;
            }
        }
        return nullptr;
    };
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    const Goap::Action* twice = drillAction(d);
    ASSERT_NE(twice, nullptr);
    EXPECT_EQ(d.mSteps[twice->mTag].mKind, StepKind::eDrillSlogs);
    EXPECT_EQ(d.mSteps[twice->mTag].mEntity, 10u);
    // (from where the lever is, with the drills off; what it gives is the Slogs dead, and the switch as it was)
    EXPECT_NE(std::find(twice->mPre.begin(), twice->mPre.end(), Goap::Fact{Key::Switch(76), 0}), twice->mPre.end());
    ASSERT_EQ(twice->mEffects.size(), 1u);
    EXPECT_EQ(twice->mEffects[0], (Goap::Fact{Key::Switch(World::HazardSwitch(20)), 1}));
    // (none with the Slogs dead, nor for a drill no switch turns or one with no Slog under it)
    World dead = world;
    dead.mSlogsAsleepGone[0] = true;
    EXPECT_EQ(drillAction(Domain::Build(g, dead, g.NodeAt(12, 100, false), nullptr)), nullptr);
    World always = world;
    always.mEntities[1].mInputs[0] = 0;
    EXPECT_EQ(drillAction(Domain::Build(g, always, g.NodeAt(12, 100, false), nullptr)), nullptr);
}

TEST(BotSlogs, AWayOutUnderADrillASwitchSetsGoingWantsThatSwitchOff)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature well = Feature(FeatureKind::eWellExpress, 300, 76, 324, 100);
    well.mDestPath = 4;
    well.mDestCamera = 1;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    World world = DrilledSlogWorld();
    const auto exitWants = [&](const World& w)
    {
        const Domain d = Domain::Build(g, w, g.NodeAt(12, 100, false), nullptr);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.compare(0, 5, "Exit ") == 0)
            {
                return std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(76), 0}) != a.mPre.end();
            }
        }
        ADD_FAILURE() << "no exit";
        return false;
    };
    EXPECT_TRUE(exitWants(world));
    // (a drill that is not over the well is nothing to it)
    World aside = world;
    aside.mEntities[1].mX1 = 200;
    aside.mEntities[1].mX2 = 224;
    EXPECT_FALSE(exitWants(aside));
}

TEST(BotDomain, ARunThatSavesRollsPastASligNotMadeYet)
{
    NavGraph g;
    g.Build(RollPastRoom());
    World world;
    // (facing right, on the screen of 750..1125, 780..1040)
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 13000, 775, 860, 799, 884));
    const s32 top = g.NodeAt(612, 720, false);
    const s32 floor = g.NodeAt(712, 880, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(floor, 0);
    const auto stepsOf = [](const Domain& d, const Goap::Plan& plan, StepKind kind)
    {
        s32 n = 0;
        for (s32 s : plan.mSteps)
        {
            n += d.mSteps[d.mActions[s].mTag].mKind == kind ? 1 : 0;
        }
        return n;
    };

    // (a region as the planner has it: its number + 1)
    const auto region = [](const Domain& d, s32 node)
    {
        return Goap::Fact{1, d.mRegions[node] + 1};
    };

    // In: off the ledge in front of it and rolled past it, onto the next screen
    const Domain in = Domain::Build(g, world, top, nullptr, false, true);
    s32 drops = 0;
    for (const Goap::Action& a : in.mActions)
    {
        const DomainStep& st = in.mSteps[a.mTag];
        if (st.mKind == StepKind::eDropPast)
        {
            drops++;
            EXPECT_EQ(st.mEntity, 13000u);
            EXPECT_EQ(g.Nodes()[g.Edges()[st.mEdge].mFrom].mX, 812);
            EXPECT_EQ(g.Nodes()[st.mOther].mX, 712);
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), region(in, top)), a.mPre.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), region(in, floor)), a.mEffects.end());
        }
    }
    EXPECT_EQ(drops, 1);

    // Out: rolled in behind it, past it and up the hoist; the hoist on its own wants it dead
    const Domain out = Domain::Build(g, world, floor, nullptr, false, true);
    const Goap::Plan up = Goap::Planner::Find(out.mStart, {region(out, top)}, out.mActions);
    ASSERT_TRUE(up.mFound) << up.mMiss;
    EXPECT_EQ(stepsOf(out, up, StepKind::eRollPast), 1);
    for (std::size_t a = 0; a < out.mActions.size(); a++)
    {
        const DomainStep& st = out.mSteps[out.mActions[a].mTag];
        if (st.mKind == StepKind::eCross && g.Edges()[st.mEdge].mKind == EdgeKind::eHoistUp && g.Edges()[st.mEdge].mFrom == g.NodeAt(812, 880, false))
        {
            EXPECT_NE(std::find(out.mActions[a].mPre.begin(), out.mActions[a].mPre.end(), Goap::Fact{Key::Mud(13000), 2}), out.mActions[a].mPre.end());
        }
    }

    // A run that saves nobody leaves it all as it was
    const Domain any = Domain::Build(g, world, top, nullptr);
    for (const DomainStep& st : any.mSteps)
    {
        EXPECT_NE(st.mKind, StepKind::eDropPast);
        EXPECT_NE(st.mKind, StepKind::eRollPast);
    }
}

// The Mines' path 2 by Secret 4: a ledge whose left end is over nothing, and a hidden well far down under the flight off
// that end, which throws him onto a floor further left. Off the end at a run he comes down into the well: a way only in
// the graph of a run that saves Mudokons.
TEST(BotNav, ARunThatSavesRunjumpsOffALedgeEndIntoAHiddenWell)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(650, 960, 800, 960, 0));
    in.mLines.push_back(Line(200, 1020, 500, 1020, 0));
    in.mLines.push_back(Line(500, 1280, 525, 1280, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 500, 1256, 524, 1280);
    well.mC = 412;
    well.mD = 1000;
    in.mFeatures.push_back(well);
    // (from the run-up's start, taken off at the end, 662)
    const auto intoWell = [](const NavGraph& g)
    {
        bool found = false;
        for (const NavEdge& e : g.Edges())
        {
            found = found || (g.Nodes()[e.mFrom].mY == 960 && e.mKind == EdgeKind::eRunJump && e.mWell >= 0 && e.mLeft && e.mX == 662);
        }
        return found;
    };
    NavGraph any;
    any.Build(in);
    EXPECT_FALSE(intoWell(any));
    in.mSaves = true;
    NavGraph saves;
    saves.Build(in);
    EXPECT_TRUE(intoWell(saves));
    // (and with a wall behind that leaves two cells to run up in, as by the Mines' ledge: from 712)
    in.mLines.push_back(Line(725, 280, 725, 1400, 2));
    NavGraph walled;
    walled.Build(in);
    EXPECT_TRUE(intoWell(walled));
    // (not into a well a little below: that is a fall, or a walk)
    in.mFeatures[0].mY1 = 1000;
    in.mFeatures[0].mY2 = 1024;
    NavGraph near;
    near.Build(in);
    EXPECT_FALSE(intoWell(near));
}

// The Mines' path 2 by Secret 4: a door on the foreground floor to a background floor on the same screen, along which two
// Sligs walk on the next screen. A run that saves Mudokons draws them to the door and takes them over from it, and goes
// onto their floor only with them dead.
TEST(BotDomain, ARunThatSavesDrawsSligsToADoor)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(200, 1020, 500, 1020, 0));
    in.mLines.push_back(Line(150, 920, 620, 920, 4));
    NavFeature fg = Feature(FeatureKind::eDoor, 300, 996, 324, 1020);
    fg.mA = 1;
    fg.mB = 2;
    fg.mCamera = 1;
    fg.mDestCamera = 1;
    NavFeature bg = Feature(FeatureKind::eDoor, 254, 896, 278, 920);
    bg.mA = 2;
    bg.mB = 1;
    bg.mCamera = 1;
    bg.mDestCamera = 1;
    bg.mHalf = true;
    in.mFeatures = {fg, bg};
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    const s32 out = g.NodeAt(312, 1020, false);
    const s32 floor = g.NodeAt(266, 920, true);
    ASSERT_GE(out, 0);
    ASSERT_GE(floor, 0);
    ASSERT_TRUE(HasEdge(g, out, floor, EdgeKind::eDoor));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 27005, 425, 902, 449, 926));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 27006, 499, 902, 524, 926));
    world.mEntities[0].mHalf = true;
    world.mEntities[1].mHalf = true;
    const auto region = [](const Domain& d, s32 node)
    {
        return Goap::Fact{Key::kRegion, d.mRegions[node] + 1};
    };

    const Domain d = Domain::Build(g, world, out, nullptr, false, true);
    EXPECT_NE(d.mRegions[out], d.mRegions[floor]);
    s32 draws = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[a.mTag];
        if (st.mKind == StepKind::eDoorDraw)
        {
            draws++;
            EXPECT_EQ(st.mEdge >= 0 ? g.Edges()[st.mEdge].mFrom : -1, out);
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), region(d, out)), a.mPre.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(27005), 2}), a.mEffects.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(27006), 2}), a.mEffects.end());
        }
        // (the way onto their floor wants them dead)
        if (st.mKind == StepKind::eCross && st.mEdge >= 0 && g.Edges()[st.mEdge].mTo == floor)
        {
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(27005), 2}), a.mPre.end());
        }
    }
    EXPECT_EQ(draws, 1);
    const Goap::Plan onto = Goap::Planner::Find(d.mStart, {region(d, floor)}, d.mActions);
    ASSERT_TRUE(onto.mFound) << onto.mMiss;
    EXPECT_EQ(d.mSteps[d.mActions[onto.mSteps[0]].mTag].mKind, StepKind::eDoorDraw);

    // One of them asleep by the map: not drawn
    World asleep = world;
    asleep.mEntities[1].mState = 1;
    const Domain none = Domain::Build(g, asleep, out, nullptr, false, true);
    for (const DomainStep& st : none.mSteps)
    {
        EXPECT_NE(st.mKind, StepKind::eDoorDraw);
    }
    // A run that saves nobody leaves it all as it was
    const Domain any = Domain::Build(g, world, out, nullptr);
    EXPECT_EQ(any.mRegions[out], any.mRegions[floor]);
    for (const DomainStep& st : any.mSteps)
    {
        EXPECT_NE(st.mKind, StepKind::eDoorDraw);
    }
}

// The Mines' path 2 by Secret 4: a mine in front of a door on a floor below the floor of a Slig, whose end it drops off
// onto the mine. A run that saves Mudokons takes the Slig over from the ledge above and walks it onto the mine.
TEST(BotDomain, ARunThatSavesWalksATakenOverSligOntoAMine)
{
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(425, 621, 550, 621, 4));
    in.mLines.push_back(Line(525, 680, 675, 680, 4));
    in.mLines.push_back(Line(475, 740, 600, 740, 4));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(487, 621, true);
    ASSERT_GE(top, 0);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 21004, 625, 660, 649, 684));
    world.mEntities[0].mHalf = true;
    world.mEntities.push_back(MakeEntity(EntityKind::eMine, 21006, 506, 729, 518, 742));
    world.mEntities[1].mHalf = true;
    world.mEntities[1].mSwitch = 22006;
    const auto ontoMine = [](const Domain& d)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eBurstSlig && d.mSteps[a.mTag].mOnto == 21006 + 1)
            {
                n++;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(22006), 1}), a.mEffects.end());
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(21004), 2}), a.mEffects.end());
            }
        }
        return n;
    };
    EXPECT_GE(ontoMine(Domain::Build(g, world, top, nullptr, false, true)), 1);
    EXPECT_EQ(ontoMine(Domain::Build(g, world, top, nullptr)), 0);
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

// The Mines' path 4: the three blind Mudokons of the ledge at 580, facing right, Abe on the floor at 720 under it. A
// hello from 3512 is answered by the one of 3462, the nearest; from 3437, facing left, by the one of 3437 over him.
TEST(BotDomain, AHelloIsAnsweredByTheNearestMudokonAbeFaces)
{
    const Domain::Hearer left{3412, 580, false};
    const Domain::Hearer mid{3437, 580, false};
    const Domain::Hearer right{3462, 580, false};
    EXPECT_FALSE(Domain::HelloReaches(3512, 720, true, mid, {left, right}));
    EXPECT_TRUE(Domain::HelloReaches(3512, 720, true, right, {left, mid}));
    // Level with it he faces it facing the other way to it
    EXPECT_TRUE(Domain::FaceForHello(3437, mid));
    EXPECT_FALSE(Domain::FaceForHello(3512, Domain::Hearer{3600, 580, true}));
    EXPECT_TRUE(Domain::HelloReaches(3437, 720, true, mid, {left, right}));
    EXPECT_FALSE(Domain::HelloReaches(3437, 720, false, mid, {left, right}));
    // From 3462 facing left the one level with him is nearest
    EXPECT_FALSE(Domain::HelloReaches(3462, 720, true, mid, {left, right}));
    // Alone, it answers from anywhere he faces it
    EXPECT_TRUE(Domain::HelloReaches(3512, 720, true, mid, {}));
}

// ---- Necrum's secret 12 ----

TEST(BotDomain, SavingMudokonsAeAUxbIsTurnedOffFromATrapDoorAZoneOpensByTurns)
{
    // Necrum's path 5: the zone of sw22 over the whole screen opens and shuts its trap doors by turns while he is on it,
    // and the UXB between two of them is done from one: "roll to the UXB, deactivate it, and roll forward before the
    // trapdoor drops away". Saving them, the crossings onto the doors want nothing of sw22, and the UXB is turned off
    // from the door; not without saves.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 225, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 225, 100, 250, 120);
    trap.mSwitch = 22;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 20, 400, 212);
    zone.mSwitch = 22;
    zone.mA = 2;
    zone.mAnyScale = true;
    in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(in);
    const s32 door = g.NodeAt(237, 100, false);
    ASSERT_GE(door, 0);
    ASSERT_GE(g.Nodes()[door].mTrapDoor, 0);
    EXPECT_TRUE(Domain::ZoneCycled(g, 22, 237, 100));
    EXPECT_FALSE(Domain::ZoneCycled(g, 22, 500, 100));
    for (const bool saves : {false, true})
    {
        World world;
        Entity uxb = MakeEntity(EntityKind::eUxb, 4000, 250, 80, 274, 104);
        uxb.mSwitch = World::HazardSwitch(uxb.mId);
        world.mEntities.push_back(uxb);
        const Domain domain = Domain::Build(g, world, g.NodeAt(112, 100, false), nullptr, false, saves);
        bool fromDoor = false;
        bool wants22 = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            fromDoor = fromDoor || (step.mKind == StepKind::eDisarm && step.mEdge == door);
            wants22 = wants22 || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(22), 0}) != a.mPre.end() ||
                      std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(22), 1}) != a.mPre.end();
        }
        EXPECT_EQ(fromDoor, saves) << domain.Text();
        EXPECT_EQ(wants22, !saves) << domain.Text();
    }
}

TEST(BotDomain, SavingMudokonsAeAGreeterBehindASlamDoorIsLuredOntoAUxb)
{
    // Necrum's path 5: the Greeter of 2375 behind the slam door of 2450 (sw25), the UXB of 2487 off. Saving them, the UXB
    // is armed from the cell away from the Greeter while the door is shut, and the rescue at the portal on the Greeter's
    // floor wants it dead; not without saves.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 200, 700, 200, 0));
    NavFeature gate = Feature(FeatureKind::eBarrier, 300, 180, 324, 204);
    gate.mSolid = true;
    gate.mStartClosed = true;
    gate.mSwitch = 25;
    in.mFeatures.push_back(gate);
    NavGraph g;
    g.Build(in);
    for (const bool saves : {false, true})
    {
        World world;
        Entity uxb = MakeEntity(EntityKind::eUxb, 4000, 350, 180, 374, 204);
        uxb.mSwitch = World::HazardSwitch(uxb.mId);
        uxb.mGone = true;
        world.mEntities.push_back(uxb);
        world.mEntities.push_back(MakeEntity(EntityKind::eGreeter, 4001, 200, 180, 224, 204));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 4002, 100, 180, 124, 204);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        Entity mud = MakeEntity(EntityKind::eMudokon, 4003, 50, 180, 74, 204);
        world.mEntities.push_back(mud);
        const Domain domain = Domain::Build(g, world, g.NodeAt(612, 200, false), nullptr, false, saves);
        bool armed = false;
        bool rescueWantsIt = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            if (step.mKind == StepKind::eDisarm && step.mOther == 2)
            {
                armed = true;
                EXPECT_EQ(g.Nodes()[step.mEdge].mX, 387) << a.mName;
                EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(25), 0}), a.mPre.end()) << a.mName;
            }
            if (step.mKind == StepKind::eRescue)
            {
                rescueWantsIt = rescueWantsIt || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(4001), 2}) != a.mPre.end();
            }
        }
        EXPECT_EQ(armed, saves) << domain.Text();
        EXPECT_EQ(rescueWantsIt, saves) << domain.Text();
    }
}

TEST(BotNecrum, ARunningJumpPastAWellOntoALowerFloor)
{
    // As measured in Necrum's path 2, Secret 11: from a stand at 2037,1640 (run a frame, then the hop) or 2012 (four
    // frames) he is down at 2187,1700, past the well of 2150..2174 that the hop off the end at 2062 comes down in
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1975, 1640, 2075, 1640, 0));
    in.mLines.push_back(Line(2150, 1700, 2250, 1700, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eWellLocal, 2150, 1690, 2174, 1700));
    NavGraph g;
    g.Build(in);
    const s32 land = g.NodeAt(2187, 1700, false);
    ASSERT_GE(land, 0);
    const NavEdge* fromTwo = FindEdge(g, g.NodeAt(2012, 1640, false), land, EdgeKind::eRunJump);
    ASSERT_NE(fromTwo, nullptr) << g.Text();
    EXPECT_EQ(fromTwo->mX, 2062);
    EXPECT_FALSE(fromTwo->mLeft);
    EXPECT_NE(FindEdge(g, g.NodeAt(2037, 1640, false), land, EdgeKind::eRunJump), nullptr);

    // Only for a run that saves Mudokons: the others' graphs are as they were
    in.mSaves = false;
    g.Build(in);
    EXPECT_EQ(FindEdge(g, g.NodeAt(2012, 1640, false), g.NodeAt(2187, 1700, false), EdgeKind::eRunJump), nullptr);

    // Nor for a well that is not on the way down: the Mudomo vault's path 11, the running jumps off 1762 and 1787,420 for a
    // well a screen away
    in.mSaves = true;
    in.mFeatures.back() = Feature(FeatureKind::eWellLocal, 2400, 1690, 2424, 1700);
    g.Build(in);
    EXPECT_EQ(FindEdge(g, g.NodeAt(2012, 1640, false), g.NodeAt(2187, 1700, false), EdgeKind::eRunJump), nullptr);
}

TEST(BotNecrum, ThrownIntoATallWallHeComesDownThisSideOfItButNotForTheSideOfHisOwnLedge)
{
    // Necrum's path 2, Secret 11: well #8000 at 1211,1780 aimed at 1161,1580, past the wall at 1150 that reaches up to
    // 1540: measured, he lands at 1162,1660 on this side of it
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1100, 1660, 1175, 1660, 0));
    in.mLines.push_back(Line(1150, 1540, 1150, 1820, 1));
    in.mLines.push_back(Line(1175, 1660, 1175, 1820, 1));
    in.mLines.push_back(Line(1125, 1780, 1325, 1780, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 1199, 1758, 1223, 1782);
    well.mC = 1161;
    well.mD = 1580;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    const s32 at = g.NodeAt(1212, 1780, false);
    ASSERT_GE(at, 0);
    EXPECT_NE(FindWellEdge(g, at, g.NodeAt(1162, 1660, false)), nullptr) << g.Text();

    // The Mudomo vault's path 11: well #1001 at 1812,360 on a ledge whose side at 1775 goes down to 500, aimed at 1712,390.
    // He flies up and over that side: it is no wall he flies into, and he is not put under the ledge at 1787,480.
    NavInput p11;
    p11.mSaves = true;
    p11.mLines.push_back(Line(1625, 320, 1725, 320, 0));
    p11.mLines.push_back(Line(325, 480, 1925, 480, 0));
    p11.mLines.push_back(Line(1725, 420, 1925, 420, 0));
    p11.mLines.push_back(Line(1750, 420, 1750, 520, 2));
    p11.mLines.push_back(Line(1750, 360, 1850, 360, 0));
    p11.mLines.push_back(Line(1775, 360, 1775, 500, 2));
    NavFeature w1001 = Feature(FeatureKind::eWellLocal, 1800, 337, 1824, 361);
    w1001.mC = 1712;
    w1001.mD = 390;
    p11.mFeatures.push_back(w1001);
    NavGraph g11;
    g11.Build(p11);
    const s32 from = g11.NodeAt(1812, 360, false);
    ASSERT_GE(from, 0);
    s32 wells = 0;
    for (const NavEdge& e : g11.Edges())
    {
        if (e.mFrom == from && e.mWell >= 0)
        {
            wells++;
            EXPECT_LT(g11.Nodes()[e.mTo].mX, 1750) << g11.Text();
        }
    }
    EXPECT_GT(wells, 0) << g11.Text();
}

TEST(BotNecrum, ARollOutFromUnderALowCeilingIntoARunningJumpCatchesALedge)
{
    // As measured in Necrum's path 2, Secret 11, "Roll while holding run and jump and pull up to the next ledge at the
    // right side": crouched at 1687,1780 under the ceiling of 1740, the roll right comes up into a run at 1774, he is off
    // at 1793 and up on 1812,1720 by the hoist of 1800..1824
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1375, 1780, 2250, 1780, 0));
    in.mLines.push_back(Line(1450, 1740, 1750, 1740, 3));
    in.mLines.push_back(Line(1800, 1720, 1875, 1720, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1800, 1720, 1824, 1781);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1687, 1780, false);
    const s32 to = g.NodeAt(1812, 1720, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    ASSERT_TRUE(g.Nodes()[from].mLow);
    const NavEdge* jump = FindEdge(g, from, to, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr) << g.Text();
    EXPECT_FALSE(jump->mLeft);
    // (taken off from the first cell out from under the ceiling)
    EXPECT_FALSE(g.Nodes()[g.NodeAt(jump->mX, 1780, false)].mLow);

    // Not to a ledge grabbed facing the other way
    in.mFeatures[0].mDir = 0;
    g.Build(in);
    EXPECT_EQ(FindEdge(g, g.NodeAt(1687, 1780, false), g.NodeAt(1812, 1720, false), EdgeKind::eRunJump), nullptr);

    // Only for a run that saves Mudokons
    in.mFeatures[0].mDir = 1;
    in.mSaves = false;
    g.Build(in);
    EXPECT_EQ(FindEdge(g, g.NodeAt(1687, 1780, false), g.NodeAt(1812, 1720, false), EdgeKind::eRunJump), nullptr);
}

TEST(BotNecrum, OutOfACoverFromBackgroundSligsTheCrossingIntoACoverIsKept)
{
    // Necrum's path 2, Secret 11, "jump down to the tall pipe": from 1162,1660 in a cover, the drop to 1187,1780 comes down
    // in the open and the hop to 1262,1780 in the pipe's cover. With a Slig in the background on that screen the hop is the
    // crossing kept.
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1100, 1660, 1175, 1660, 0));
    in.mLines.push_back(Line(1150, 1540, 1150, 1820, 1));
    in.mLines.push_back(Line(1175, 1660, 1175, 1820, 1));
    in.mLines.push_back(Line(1125, 1780, 1325, 1780, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 1125, 1560, 1200, 1680));
    in.mFeatures.push_back(Feature(FeatureKind::eZCover, 1225, 1680, 1290, 1799));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(1162, 1660, false);
    const s32 open = g.NodeAt(1187, 1780, false);
    const s32 pipe = g.NodeAt(1262, 1780, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(open, 0);
    ASSERT_GE(pipe, 0);
    ASSERT_TRUE(g.Nodes()[top].mZCover);
    ASSERT_FALSE(g.Nodes()[open].mZCover);
    ASSERT_TRUE(g.Nodes()[pipe].mZCover);
    ASSERT_TRUE(HasEdge(g, top, open, EdgeKind::eFall)) << g.Text();
    ASSERT_TRUE(HasEdge(g, top, pipe, EdgeKind::eHop)) << g.Text();

    World world;
    EXPECT_FALSE(Domain::BackgroundShooters(g, world, open));
    SligAt slig;
    slig.mX = 1300;
    slig.mY = 1690;
    slig.mZShoot = true;
    world.mSligs.push_back(slig);
    EXPECT_TRUE(Domain::BackgroundShooters(g, world, open));

    const Domain d = Domain::Build(g, world, top, nullptr, false, true);
    s32 down = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        if (step.mKind != StepKind::eCross)
        {
            continue;
        }
        const NavEdge& e = g.Edges()[step.mEdge];
        if (e.mFrom == top && d.mRegions[e.mTo] == d.mRegions[pipe])
        {
            down++;
            EXPECT_EQ(e.mTo, pipe) << a.mName;
        }
    }
    EXPECT_EQ(down, 1);
}

TEST(BotTasks, AShutAwayMudokonIsFreedByATripOverNoOtherFootSwitch)
{
    NavInput in;
    World world;
    Zulag13Doors(in, world);
    NavGraph g;
    g.Build(in);
    // (each door's switch value that opens it, from the walk through it)
    s32 open[2] = {-1, -1};
    const s32 through[2][2] = {{2337, 2362}, {2437, 2462}};
    for (s32 i = 0; i < 2; i++)
    {
        const s32 a = g.NodeAt(through[i][0], 1260, false, 10);
        const s32 b = g.NodeAt(through[i][1], 1260, false, 10);
        for (const NavEdge& e : g.Edges())
        {
            s32 sw = 0;
            s32 value = 0;
            if (e.mKind == EdgeKind::eWalk && e.mFrom == a && e.mTo == b && g.Condition(e, &sw, &value))
            {
                open[i] = value;
            }
        }
        ASSERT_GE(open[i], 0);
    }
    // The door of 2362 shut, the one of 2462 open; Abe at 2612, the Mudokon at 2312 behind both
    world.mSwitches[115] = 1 - open[0];
    world.mSwitches[150] = open[1];
    Entity mud = MakeEntity(EntityKind::eMudokon, 1, 2300, 1236, 2324, 1260);
    mud.mLive = true;
    mud.mLiveX = 2312;
    mud.mLiveY = 1260;
    const s32 abe = g.NodeAt(2612, 1260, false, 10);
    ASSERT_GE(abe, 0);
    EXPECT_TRUE(GoToTask::ShutAway(g, world, mud, abe));
    // To the plate of 2412 and back: walked over, the plate of 2512 would shut the door of 2462 in front of him. Hopped
    // over both ways, only switch 115 is changed, and the Mudokon has his way to him.
    const Entity& plate = world.mEntities[1];
    std::map<s32, s32> state;
    std::vector<std::array<s32, 3>> steps;
    ASSERT_TRUE(GoToTask::PlateTrip(g, world, abe, g.NodeAt(2412, 1260, false, 10), plate, state, steps));
    EXPECT_EQ(state.count(150), 0u);
    ASSERT_EQ(state.count(115), 1u);
    EXPECT_EQ(state[115], open[0]);
    s32 hops = 0;
    for (const std::array<s32, 3>& step : steps)
    {
        hops += step[1] == 1 ? 1 : 0;
    }
    EXPECT_GE(hops, 2);
    EXPECT_FALSE(GoToTask::ShutAway(g, world, mud, abe, &state));
    // With the door of 2462 shut there is no way to the plate of 2412 at all
    world.mSwitches[150] = 1 - open[1];
    state.clear();
    steps.clear();
    EXPECT_FALSE(GoToTask::PlateTrip(g, world, abe, g.NodeAt(2412, 1260, false, 10), plate, state, steps));
}

// AO, saving them: what killed him at every moment tried is ruled out in the path, and the run goes on from the path's own
// first save, not the run's very first. Kept to one, the Scrabania temple's path 6 (lever 7005) went back to RuptureFarms'
// first frame and was STUCK in Paramonia, aosa/bs1.
TEST(BotLevel, AnActionRuledOutInAPathGoesBackToThatPathsFirstSaveNotTheRunsFirst)
{
    const s32 key = 11006;
    EXPECT_EQ(::Bot::Bot::RuledOutSavesKept({1015, 2001, 9006, key, key, key}, key), 4u);
    // (in it before, out and back: where he came in the last time)
    EXPECT_EQ(::Bot::Bot::RuledOutSavesKept({1015, key, key, 11010, key, key}, key), 5u);
    EXPECT_EQ(::Bot::Bot::RuledOutSavesKept({key}, key), 1u);
    // (none in this path: all kept, the newest is gone back to)
    EXPECT_EQ(::Bot::Bot::RuledOutSavesKept({1015, 2001}, key), 2u);
}

// AO, saving them: what was ruled out in a path for good is let go when he comes into that path again with nothing changed,
// as the only way on may be what it was. The Scrabania temple's path 6 on seed 1: lever 7005 ruled out, STUCK going into the
// path a 4th time with no plan, tx1o1_s1.
TEST(BotLevel, WhatWasRuledOutInAPathIsLetGoOnComingIntoItAgainWithNothingChanged)
{
    std::set<std::pair<s32, std::string>> ruled = {{11006, "Use Lever#7005 sw21 on"}, {11006, "Exit 6709,315 to path 10"}, {11003, "Use Lever#1 sw2 on"}};
    EXPECT_EQ(::Bot::Bot::ForgetRuledOut(ruled, 11006), 2);
    ASSERT_EQ(ruled.size(), 1u);
    EXPECT_EQ(ruled.begin()->first, 11003);
    EXPECT_EQ(::Bot::Bot::ForgetRuledOut(ruled, 11006), 0);
}

// Brewery path 1 (Zulag 1), its rescue spent: given up, back to the first save of the path's last stretch (where he came in);
// the probe died 430 times at the lift and ended STUCK, b23/runs/b1p1
TEST(BotTasks, ASpentZulag1GoesBackToWhereHeCameIn)
{
    const s32 key = 6001;
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({6023, key, key, key}, key), 1);
    // (been in it before, out and back: the newest coming in)
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({key, key, 6023, key, key}, key), 3);
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({key, key, 6023}, key), -1);
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({}, key), -1);
    EXPECT_EQ(::Bot::Bot::FirstSaveOfPath({key}, key), 0);
    EXPECT_FALSE(::Bot::Bot::ZulagOneSpent(0, 0));
    EXPECT_FALSE(::Bot::Bot::ZulagOneSpent(::Bot::Bot::kZulagOneTries - 1, ::Bot::Bot::kZulagOneFrames - 1));
    EXPECT_TRUE(::Bot::Bot::ZulagOneSpent(::Bot::Bot::kZulagOneTries, 0));
    EXPECT_TRUE(::Bot::Bot::ZulagOneSpent(0, ::Bot::Bot::kZulagOneFrames));
}

TEST(BotDomain, Zulag1sLiftIsBroughtBeforeAGlukkonIsCalledInInAeSaveAll)
{
    // Zulag 1 (the Brewery's path 1): "With Abe, bring the lift back down, climb back up via the yellow ledges to the left, and
    // summon another Glukkon." Its bringing needs the summoning switch (153) off; elsewhere, and in the other runs, as before.
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 100, 100, 176, 124);
    top.mSwitch = 160;
    in.mFeatures.push_back(top);
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    World world;
    world.mBrewery = true;
    world.mSwitches[160] = 1;
    world.mLifts.push_back({104, 172, 300});
    world.mGlukkonSpawn.push_back({153, 50, 300, false});
    const auto needsOff = [&](bool saves, s32 path)
    {
        in.mSaves = saves;
        in.mPath = path;
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 300, false), nullptr, false, saves);
        s32 brings = 0;
        s32 off = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Bring the lift", 0) == 0)
            {
                brings++;
                off += std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(153), 0}) != a.mPre.end() ? 1 : 0;
            }
        }
        EXPECT_GE(brings, 1);
        return brings == off ? 1 : off == 0 ? 0 : -1;
    };
    EXPECT_EQ(needsOff(true, 1), 1);
    EXPECT_EQ(needsOff(true, 2), 0);
}

// AE, saving them, the Brewery's path 5 (Zulag 6): the five whose way wants switch 36 off to walk past its wall and on to drop
// through its trap doors. Led as far as the doors (the opening value left out), then dropped by the lever (TrapGathers).
TEST(BotDomain, ZulagSixsTrapDropIsSplitAtTheDoors)
{
    const std::vector<Goap::Fact> both{{Key::kRegion, 2}, {Key::Mud(1001), 0}, {Key::Switch(31), 1}, {Key::Switch(36), 0}, {Key::Switch(36), 1}};
    std::vector<Goap::Fact> lead;
    ASSERT_TRUE(Domain::TrapDropSplit(both, 36, 1, 0, lead));
    EXPECT_EQ(lead.size(), 4u);
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 1}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(31), 1}), lead.end());
    // (the wall's value taken out of the rescue's wants by the open door's, as once #9000 is saved: put back for the lead)
    const std::vector<Goap::Fact> openOnly{{Key::kRegion, 2}, {Key::Switch(31), 1}, {Key::Switch(36), 1}};
    ASSERT_TRUE(Domain::TrapDropSplit(openOnly, 36, 1, 0, lead));
    EXPECT_EQ(lead.size(), 3u);
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 1}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    // (a door that opens on 0 the other way round)
    ASSERT_TRUE(Domain::TrapDropSplit(both, 36, 0, 1, lead));
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    // Not a way with no wall that wants the other value, nor a rescue that doesn't want the door open
    EXPECT_FALSE(Domain::TrapDropSplit(both, 36, 1, 1, lead));
    const std::vector<Goap::Fact> shutOnly{{Key::kRegion, 2}, {Key::Switch(36), 0}, {Key::Switch(31), 1}};
    EXPECT_FALSE(Domain::TrapDropSplit(shutOnly, 36, 1, 0, lead));
}

// The Brewery's path 5: Slig#5003's floor over the floor of Lever sw37, whose wall only flashes on (a zone over the lever's
// floor puts 37 off again), and a wall of 36 the Slig's beat never reaches. Saving them there, the Slig is zapped by pulls of
// that lever timed to it (eZapPulse), and no wait for a wall is planned; elsewhere as before.
TEST(BotDomain, ZulagSixsSligIsZappedByPullsOfTheFlashingLeverOnly)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 300, 80, 324, 104);
    wall.mSwitch = 37;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    NavFeature far = Feature(FeatureKind::eBarrier, 50, 80, 74, 104);
    far.mSwitch = 36;
    far.mBeam = true;
    in.mFeatures.push_back(far);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 180, 400, 210);
    zone.mSwitch = 37;
    zone.mA = 1;
    in.mFeatures.push_back(zone);
    in.mIsAe = true;
    in.mSaves = true;
    in.mPath = 5;
    World world;
    world.mBrewery = true;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 1, 100, 180, 174, 204));
    world.mEntities.back().mSwitch = 37;
    world.mEntities.back().mOp = 1;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 3, 250, 180, 324, 204));
    world.mEntities.back().mSwitch = 36;
    world.mEntities.back().mOp = 2;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 2, 200, 76, 224, 100));
    const auto found = [&world](const NavInput& input, const std::string& prefix, const Goap::Action** out)
    {
        NavGraph g;
        g.Build(input);
        static Domain d;
        d = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr, false, true);
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind(prefix, 0) == 0)
            {
                n++;
                if (out)
                {
                    *out = &a;
                }
            }
        }
        return n;
    };
    {
        NavGraph g;
        g.Build(in);
        EXPECT_EQ(Domain::FlashLever(g, world, 37), 1u);
        EXPECT_EQ(Domain::FlashLever(g, world, 36), 0u);
    }
    const Goap::Action* pulse = nullptr;
    EXPECT_EQ(found(in, "Pulse Lever#1 sw37 to zap Slig#2", &pulse), 1);
    ASSERT_NE(pulse, nullptr);
    EXPECT_NE(std::find(pulse->mPre.begin(), pulse->mPre.end(), Goap::Fact{Key::Mud(2), 0}), pulse->mPre.end());
    EXPECT_EQ(pulse->mPre.size(), 2u);
    EXPECT_EQ(pulse->mPre[0].mKey, Key::kRegion);
    EXPECT_NE(std::find(pulse->mEffects.begin(), pulse->mEffects.end(), Goap::Fact{Key::Mud(2), 2}), pulse->mEffects.end());
    EXPECT_EQ(found(in, "ElectricWall sw", nullptr), 0);
    // (elsewhere: the waits as before, no pulses)
    NavInput other = in;
    other.mPath = 4;
    EXPECT_EQ(found(other, "Pulse Lever#", nullptr), 0);
    EXPECT_EQ(found(other, "ElectricWall sw37 gets Slig#2", nullptr), 1);
    // The pull is timed so that the wall is on as the Slig walks through it
    EXPECT_TRUE(ZapPulseTask::PullNow(1300, false, true, 1350, 14));
    EXPECT_FALSE(ZapPulseTask::PullNow(1200, false, true, 1350, 14));
    EXPECT_FALSE(ZapPulseTask::PullNow(1300, true, true, 1350, 14));
    EXPECT_TRUE(ZapPulseTask::PullNow(1395, true, true, 1350, 14));
    EXPECT_TRUE(ZapPulseTask::PullNow(1355, true, false, 1350, 14));
}

// The Barracks' Block 1 (path 10): #6008 led to lift 116 (575..652 at 480) walks on to it from 567 and stops at 587, on it. He
// stepped out of the pipe's cover to the far end for it, and the Sligs in the background shot it
TEST(BotTasks, BarracksMudokonWalkingOnToTheLiftHasNotStoppedOffIt)
{
    LiftAt lift;
    lift.mX1 = 575;
    lift.mX2 = 652;
    lift.mY = 480;
    Entity mud;
    mud.mKind = EntityKind::eMudokon;
    mud.mLive = true;
    mud.mFollowing = true;
    mud.mLiveX = 567;
    mud.mLiveY = 479;
    mud.mLiveMoving = true;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, false), 638);
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 0);
    // Stopped there: to the far end, as before
    mud.mLiveMoving = false;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 638);
    mud.mLiveX = 670;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 589);
    // On it, or too far off
    mud.mLiveX = 587;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 0);
    mud.mLiveX = 450;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, true), 0);
}

TEST(BotDomain, BreweryZulagFoursGreeterOffThePortalsScreenIsNotWaitedFor)
{
    // Greeter#1008 at 662 on its own screen, portal #3004 at 962: #4005 at 1262 isn't waited on it, #1005 at 437 is
    EXPECT_TRUE(Domain::GreeterOffTheWay(662, 1262, 962, false));
    EXPECT_FALSE(Domain::GreeterOffTheWay(662, 437, 962, false));
    // On the portal's screen: always
    EXPECT_FALSE(Domain::GreeterOffTheWay(837, 1262, 962, true));
    EXPECT_FALSE(Domain::GreeterOffTheWay(1100, 1262, 962, false));
}

TEST(BotTasks, BreweryZulagFoursSligThatStaysOnItsFloorIsHungUnderAgain)
{
    // Still on the floor at 340 after 300 frames: again, three times at most
    EXPECT_TRUE(SligCallTask::SligStaysOver(339, 340, false, 300, 0));
    EXPECT_FALSE(SligCallTask::SligStaysOver(339, 340, false, 299, 0));
    EXPECT_FALSE(SligCallTask::SligStaysOver(339, 340, false, 300, 3));
    // Coming down off it
    EXPECT_FALSE(SligCallTask::SligStaysOver(404, 340, false, 300, 0));
    EXPECT_FALSE(SligCallTask::SligStaysOver(347, 340, true, 300, 0));
}

TEST(BotDomain, BreweryZulagFoursGreeterInTheGasIsShotBeforeItsLever)
{
    // Greeter#1008 (650..674,444) in the gas of sw202 (425..753, 340..442); #3005 at 837 not in the gas of sw203 (1124..1452)
    EXPECT_TRUE(Domain::GreeterInGas(662, 444, 425, 753, 340, 442));
    EXPECT_FALSE(Domain::GreeterInGas(837, 444, 1124, 1452, 341, 443));
    EXPECT_FALSE(Domain::GreeterInGas(662, 720, 425, 753, 340, 442));
}

TEST(BotTasks, BreweryZulagTensTopSligIsWaitedForOffTheScreenAsItIs)
{
    EXPECT_EQ(ClearSligTask::ChantWaitUnits(true, true), 20);
    EXPECT_EQ(ClearSligTask::ChantWaitUnits(false, true), 6);
    EXPECT_EQ(ClearSligTask::ChantWaitUnits(false, false), 20);
}

// Zulag 13's plate of 1937 under him for the switch (119) of his electric wall at 2012 further on: not done leading the
// Mudokons over it with him short of it, or they go over it again after him as he goes through the wall
TEST(BotTasks, LeadingThemOverAWallsPlateEndsPastIt)
{
    NavInput in;
    NavFeature wall = Feature(FeatureKind::eBarrier, 2000, 1100, 2025, 1140);
    wall.mSwitch = 119;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    EXPECT_FALSE(LeadBelowTask::SideDone(in, 119, 1937, 1887));
    EXPECT_FALSE(LeadBelowTask::SideDone(in, 119, 1937, 1937));
    EXPECT_TRUE(LeadBelowTask::SideDone(in, 119, 1937, 1962));
    // (another switch's plate, or one past the wall: as before)
    EXPECT_TRUE(LeadBelowTask::SideDone(in, 120, 1937, 1887));
    EXPECT_TRUE(LeadBelowTask::SideDone(in, 119, 2061, 2037));
    // (a wall that isn't electric: as before)
    in.mFeatures[0].mBeam = false;
    EXPECT_TRUE(LeadBelowTask::SideDone(in, 119, 1937, 1887));
}

// Brewery path 20 (Zulag 13): the Mudokons a floor under him, at 1260, through the pair of slam doors of 1612/1712 and the
// one of 2362/2462, he up at 1140 on their far side. Each pair's first door shut on some: his plate for it; all through
// it and the second shut: his plate between his doors (1612/1712), or theirs on his side (2362/2462, where his own would
// shut him in). Left at 1687 and at 2343, p20/runs/base_*.

TEST(BotTasks, TheMudokonsUnderHimAreLetThroughEachPairOfZulag13sDoors)
{
    using Act = GateShepherdTask::Act;
    const std::vector<GateShepherdTask::Gate>& gates = GateShepherdTask::Zulag13();
    ASSERT_EQ(gates.size(), 4u);
    const GateShepherdTask::Gate& first = gates[0];
    const GateShepherdTask::Gate& last = gates[1];
    const GateShepherdTask::Gate& start = gates[2];
    const GateShepherdTask::Gate& second = gates[3];
    // (962 open at 147 = 0, on its own, his plate for it the one of 1012 past it: two shut out at 937 by those before them over
    // their plate of 912 (nec/c67_full): opened again; open, waited for; all past it, those far on included: done)
    EXPECT_EQ(GateShepherdTask::Decide(second, {937, 937, 1037, 1062, 1087}, 1, 0), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(second, {937, 937, 1037}, 0, 0), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(second, {962, 1037}, 1, 0), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(second, {1037, 1062, 1487}, 1, 0), Act::eDone);
    // (862 open at 146 = 1, his plate for it between his doors: only that door is his here. Shut on one at 837 by those
    // before it over their plate of 812: opened again; open, those still coming are waited for; all past it: done, with
    // 962 shut on them or not)
    EXPECT_EQ(GateShepherdTask::Decide(start, {837, 937, 937}, 0, 1), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(start, {462, 912}, 1, 0), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(start, {862, 937}, 0, 1), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(start, {912, 937, 937}, 0, 1), Act::eDone);
    EXPECT_EQ(GateShepherdTask::Decide(start, {937}, 1, 1), Act::eDone);
    EXPECT_EQ(GateShepherdTask::Decide(start, {300, 1037}, 0, 1), Act::eDone);
    // (one past 1712 on the far side of their plate of 1762 there, the others between the doors: he goes over to 1712 for it
    // to stop on the plate. Not with one on it or short of it, nor with one still before 1612)
    EXPECT_TRUE(GateShepherdTask::Lures(first, {1687, 1687, 1787}));
    EXPECT_FALSE(GateShepherdTask::Lures(first, {1687, 1687, 1762}));
    EXPECT_FALSE(GateShepherdTask::Lures(first, {1687, 1737}));
    EXPECT_FALSE(GateShepherdTask::Lures(first, {1587, 1687, 1837}));
    EXPECT_FALSE(GateShepherdTask::Lures(first, {1687, 1962}));
    EXPECT_FALSE(GateShepherdTask::Lures(last, {2412, 2600}));
    // (1612 open at 149 = 0, 1712 at 148 = 1)
    EXPECT_EQ(GateShepherdTask::Decide(first, {1587, 1587, 1562}, 1, 0), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(first, {1587, 1662}, 1, 1), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(first, {1662, 1687}, 0, 0), Act::eTrip2);
    // (his way to his plate of 1662 is through his door of 1712, open at 149 = 0 as theirs of 1612 is: that first)
    EXPECT_EQ(GateShepherdTask::Decide(first, {1662, 1687}, 1, 0), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(first, {1662, 1687}, 0, 1), Act::eWait);
    // (those before the first door with it open stand there, the second shut on those between: the second)
    EXPECT_EQ(GateShepherdTask::Decide(first, {1587, 1662}, 0, 0), Act::eTrip2);
    // (one in a door: on its way)
    EXPECT_EQ(GateShepherdTask::Decide(first, {1612, 1662}, 1, 0), Act::eWait);
    // (none behind either door: the ones past the second, or before the gate's first x, are not its)
    EXPECT_EQ(GateShepherdTask::Decide(first, {}, 1, 0), Act::eDone);
    EXPECT_EQ(GateShepherdTask::Decide(first, {1762, 987}, 1, 0), Act::eDone);
    // (2362 open at 115 = 0, 2462 at 150 = 1)
    EXPECT_EQ(GateShepherdTask::Decide(last, {2337, 2312}, 1, 0), Act::eFlip1);
    EXPECT_EQ(GateShepherdTask::Decide(last, {2412, 2437}, 1, 0), Act::eHold2);
    EXPECT_EQ(GateShepherdTask::Decide(last, {2412}, 1, 1), Act::eWait);
    EXPECT_EQ(GateShepherdTask::Decide(last, {2343, 2412}, 0, 0), Act::eHold2);
    EXPECT_EQ(GateShepherdTask::Decide(last, {2537}, 1, 0), Act::eDone);

    World world;
    Entity mud = MakeEntity(EntityKind::eMudokon, 1, 1675, 1236, 1699, 1260);
    mud.mLive = true;
    mud.mLiveX = 1687;
    mud.mLiveY = 1260;
    world.mEntities.push_back(mud);
    mud.mId = 2;
    mud.mLiveX = 2343;
    world.mEntities.push_back(mud);
    mud.mId = 3;
    mud.mLiveX = 2537;
    world.mEntities.push_back(mud);
    mud.mId = 4;
    mud.mLiveX = 2412;
    mud.mGone = true;
    world.mEntities.push_back(mud);
    EXPECT_EQ(GateShepherdTask::MudsOf(first, world), std::vector<s32>({1687}));
    EXPECT_EQ(GateShepherdTask::MudsOf(last, world), std::vector<s32>({2343}));

    // His trip from 1787 to his plate of 1662 (148) between his doors of 1612 (open at 148 = 1) and 1712 (open at 149 =
    // 0), and back: over no other plate (his 1762 is 149, which would shut the door of 1712 behind him)
    NavInput in;
    in.mIsAe = true;
    in.mLines.push_back(Line(1450, 1140, 1950, 1140, 0));
    const s32 doorX[2] = {1600, 1700};
    const s32 doorSw[2] = {148, 149};
    const bool closed[2] = {true, false};
    for (s32 i = 0; i < 2; i++)
    {
        NavFeature door = Feature(FeatureKind::eBarrier, doorX[i], 1120, doorX[i] + 24, 1144);
        door.mSwitch = doorSw[i];
        door.mSolid = true;
        door.mStartClosed = closed[i];
        in.mFeatures.push_back(door);
    }
    const s32 plateX[3] = {1550, 1650, 1750};
    const s32 plateSw[3] = {149, 148, 149};
    World top;
    for (s32 i = 0; i < 3; i++)
    {
        Entity plate = MakeEntity(EntityKind::eFootSwitch, 5000 + static_cast<u32>(i), plateX[i], 1120, plateX[i] + 24, 1144);
        plate.mSwitch = plateSw[i];
        plate.mOp = 2;
        top.mEntities.push_back(plate);
        NavFeature feature = Feature(FeatureKind::ePlate, plateX[i], 1120, plateX[i] + 24, 1144);
        feature.mSwitch = plateSw[i];
        in.mFeatures.push_back(feature);
    }
    NavGraph g;
    g.Build(in);
    top.mSwitches[148] = 0;
    top.mSwitches[149] = 0;
    const s32 from = g.NodeAt(first.mStand1X, 1140, false, 10);
    const s32 plate = g.NodeAt(first.mPlate2X, 1140, false, 10);
    ASSERT_GE(from, 0);
    ASSERT_GE(plate, 0);
    std::map<s32, s32> state;
    std::vector<std::array<s32, 3>> steps;
    ASSERT_TRUE(GoToTask::PlateTrip(g, top, from, plate, top.mEntities[1], state, steps)) << g.Text();
    EXPECT_EQ(state.count(149), 0u);
    ASSERT_EQ(state.count(148), 1u);
    EXPECT_EQ(state[148], first.mOpen2);
    // (not from on his plate of 1762: the way back would end on it. GateShepherdTask steps off it first.)
    state.clear();
    steps.clear();
    EXPECT_FALSE(GoToTask::PlateTrip(g, top, g.NodeAt(first.mPlate1X, 1140, false, 10), plate, top.mEntities[1], state, steps));
}

// Brewery path 20 (Zulag 13), stuck after a rescue there: back to the first save made after it (2912,880, just after the
// rescue), not to a newer one made where he was stuck, nor, from the fourth time, to the path's start: 3 saved were lost,
// p20/runs/base_sw
TEST(BotTasks, AStuckZulag13GoesBackToTheFirstSaveAfterItsLastRescue)
{
    const s32 key = 6020;
    // (the path before, then this path: its start 240, two more, the rescue to 243, saves after it)
    const std::vector<std::pair<s32, s32>> saves{{6025, 240}, {key, 240}, {key, 240}, {key, 240}, {key, 243}, {key, 243}, {key, 243}};
    EXPECT_EQ(::Bot::Bot::FirstSaveAfterRescue(saves, key), 4);
    // (a second rescue: after that one)
    std::vector<std::pair<s32, s32>> more = saves;
    more.push_back({key, 244});
    more.push_back({key, 244});
    EXPECT_EQ(::Bot::Bot::FirstSaveAfterRescue(more, key), 7);
    // (none saved on this path: none; the rescue before the path came in is not this path's)
    EXPECT_EQ(::Bot::Bot::FirstSaveAfterRescue({{6025, 240}, {6025, 241}, {key, 241}, {key, 241}}, key), -1);
    EXPECT_EQ(::Bot::Bot::FirstSaveAfterRescue({}, key), -1);
}

// Zulag 7's last lift (1625..1701,1500): the group led onto it together is the blind ones live on the floor by the one led,
// not one on another floor, too far off, sighted or gone
TEST(BotTasks, TheBlindGroupByALiftIsTheBlindOnesOfItsFloorNearIt)
{
    World world;
    const auto mud = [&world](u32 id, s32 x, s32 y, bool blind)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mBlind = blind;
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        world.mEntities.push_back(e);
    };
    mud(1000, 1537, 1500, true);
    mud(3003, 1562, 1500, true);
    mud(3004, 1537, 1420, true);
    mud(3005, 1800, 1500, true);
    mud(3006, 1512, 1500, false);
    mud(3007, 1587, 1500, true);
    world.mEntities.back().mGone = true;
    const std::vector<const Entity*> group = RescueTask::BlindGroupBy(world, world.mEntities[0], 100);
    std::vector<u32> ids;
    for (const Entity* e : group)
    {
        ids.push_back(e->mId);
    }
    EXPECT_EQ(ids, (std::vector<u32>{1000, 3003}));
}

// FeeCo's path 10: the drop off the ledge onto the Greeters' floor is dear by the fall where the hoist down goes there too
TEST(BotDomain, AFallOntoAGreetersFloorBesideAHoistIsKnown)
{
    const auto build = [](bool hoist, NavGraph& g)
    {
        NavInput in;
        in.mIsAe = true;
        in.mLines.push_back(Line(0, 100, 124, 100, 0));
        in.mLines.push_back(Line(0, 220, 360, 220, 0));
        if (hoist)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eHoist, 100, 100, 124, 215));
        }
        g.Build(in);
    };
    const auto fall = [](const NavGraph& g) -> const NavEdge*
    {
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eFall && g.Nodes()[e.mFrom].mY == 100 && g.Nodes()[e.mTo].mY == 220)
            {
                return &e;
            }
        }
        return nullptr;
    };
    const auto world = [](s32 x)
    {
        World w;
        Entity g = MakeEntity(EntityKind::eGreeter, 4000, x - 10, 190, x + 10, 220);
        g.mLive = true;
        g.mLiveX = x;
        g.mLiveY = 219;
        w.mEntities.push_back(g);
        return w;
    };
    NavGraph withHoist;
    build(true, withHoist);
    const NavEdge* e = fall(withHoist);
    ASSERT_NE(e, nullptr);
    const s32 landX = withHoist.Nodes()[e->mTo].mX;
    EXPECT_TRUE(Domain::FallOntoGreeters(withHoist, world(landX + 40), *e));
    EXPECT_FALSE(Domain::FallOntoGreeters(withHoist, World(), *e));
    NavGraph noHoist;
    build(false, noHoist);
    const NavEdge* e2 = fall(noHoist);
    ASSERT_NE(e2, nullptr);
    EXPECT_FALSE(Domain::FallOntoGreeters(noHoist, world(landX + 40), *e2));
}

// FeeCo's path 5: of two blind Mudokons following him, the one ahead on the floor where they are to stop is found; not one
// behind, on another floor, not following, sighted or gone
TEST(BotTasks, TheBlindOneAheadOnTheStopsFloorIsFound)
{
    World world;
    const auto mud = [&world](u32 id, s32 x, s32 y, bool blind, bool following)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mBlind = blind;
        e.mFollowing = following;
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        world.mEntities.push_back(e);
    };
    mud(2006, 1950, 720, true, true);
    mud(2007, 1987, 879, true, true);
    mud(2008, 1990, 720, true, true);
    mud(2009, 1995, 880, true, false);
    mud(2010, 2000, 880, false, true);
    mud(2011, 1960, 880, true, true);
    mud(2012, 2002, 880, true, true);
    world.mEntities.back().mGone = true;
    const Entity* front = RescueTask::BlindAheadOf(world, world.mEntities[0], 880, 1);
    ASSERT_NE(front, nullptr);
    EXPECT_EQ(front->mId, 2007u);
    EXPECT_EQ(RescueTask::BlindAheadOf(world, world.mEntities[0], 880, -1), nullptr);
    EXPECT_EQ(RescueTask::BlindAheadOf(world, world.mEntities[1], 880, 1), nullptr);
    // And on its own floor, the one that set off first and is ahead of it there (seed 5, fe3/d5)
    const Entity* own = RescueTask::BlindAheadOf(world, world.mEntities[0], 720, 1);
    ASSERT_NE(own, nullptr);
    EXPECT_EQ(own->mId, 2008u);
}

// Zulag 8's pen of switch 22, cut down: its lever (875..952) between the pen's walls at 850 and 975. Saving them in the
// Brewery's path 3, a flying Slig pulls it from 22 to its left or 20 to its right (it finds the lever 25..50 ahead and goes to
// it by itself), which leaves room for its side and its run in; anywhere else from the usual 46.
TEST(BotFlierTargets, ALeverInAPenIsPulledFromNearerInOnTheBrewerysPath3)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(825, 620, 976, 620, 0));
    in.mLines.push_back(Line(850, 460, 850, 620, 1));
    in.mLines.push_back(Line(975, 360, 975, 640, 2));
    const Entity lever = MakeEntity(EntityKind::eLever, 2006, 875, 600, 952, 624);
    for (const s32 path : {2, 3})
    {
        for (const bool brewery : {false, true})
        {
            in.mPath = path;
            World world;
            world.mBrewery = brewery;
            const bool pen = path == 3 && brewery;
            const FlierFlight::Shot left = Domain::FlierLeverPull(in, world, lever, false);
            const FlierFlight::Shot right = Domain::FlierLeverPull(in, world, lever, true);
            EXPECT_EQ(left.mX, pen ? 891 : 867);
            EXPECT_EQ(right.mX, pen ? 933 : 959);
            EXPECT_EQ(left.mWaitX, left.mX);
            EXPECT_EQ(left.mY, 597);
            EXPECT_FALSE(left.mFaceLeft);
            EXPECT_TRUE(right.mFaceLeft);
        }
    }
    // (a lever with a wall on one side only: from that side nearer in, from the other as ever)
    in.mPath = 3;
    in.mLines.pop_back();
    World world;
    world.mBrewery = true;
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, true).mX, 959);
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, false).mX, 891);
    // (Zulag 8's lever of 27 at 2963, 88 from the wall at 2875: the run in from 46 would be 3 into the flying Slig's side of it)
    NavInput box;
    box.mIsAe = true;
    box.mSaves = true;
    box.mPath = 3;
    box.mLines.push_back(Line(2875, 620, 2875, 760, 1));
    const Entity lever27 = MakeEntity(EntityKind::eLever, 11003, 2925, 700, 3002, 724);
    EXPECT_EQ(Domain::FlierLeverPull(box, world, lever27, false).mX, 2941);
    box.mLines[0] = Line(2865, 620, 2865, 760, 1);
    EXPECT_EQ(Domain::FlierLeverPull(box, world, lever27, false).mX, 2917);
}

// Zulag 2's Lever#2002 (1600..1676 at 860), cut down: walls 38 to its left and 14 to its right. Saving them in the Brewery's
// Zulag 2, a flying Slig pulls it from the near side of the wall it can't go through, 30 past it; from its left as for path 3.
// Elsewhere, from the usual 46, which on its left the wall held it short of (z2/runs/r26_s1).
TEST(BotFlierTargets, ALeverWalledInOnZulag2IsPulledFromPastTheWall)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mPath = 2;
    in.mLines.push_back(Line(1600, 700, 1600, 900, 1));
    in.mLines.push_back(Line(1652, 700, 1652, 900, 2));
    const Entity lever = MakeEntity(EntityKind::eLever, 2002, 1600, 840, 1676, 864);
    World world;
    world.mBrewery = true;
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, false).mX, 1592);
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, true).mX, 1684);
    in.mZulag2 = true;
    const FlierFlight::Shot left = Domain::FlierLeverPull(in, world, lever, false);
    const FlierFlight::Shot right = Domain::FlierLeverPull(in, world, lever, true);
    EXPECT_EQ(left.mX, 1616);
    EXPECT_EQ(right.mX, 1682);
    EXPECT_EQ(right.mWaitX, 1682);
    EXPECT_TRUE(right.mFaceLeft);
    world.mBrewery = false;
    EXPECT_EQ(Domain::FlierLeverPull(in, world, lever, true).mX, 1684);
}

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
    in.mIsAe = true;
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

// Zulag 8's pens, cut down: three Mudokons on the trap doors of switches 42, 40 and 28, each rescued from the floor once its
// trap door is open ("dropped through its trap door first"), and a flying Slig's pulls that open 42 and 40 but not 28. The two
// are led to the portal together, the one furthest right first and the one nearest the portal leading, after the Slogs of
// the floor are got; every rescue of the three one at a time is left out, and so is a Mudokon's pull of a lever.
TEST(BotDomain, TheMudokonsDroppedFromThePensAreLedToThePortalTogether)
{
    Domain d;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 2007, 950, 600, 974, 624));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 3003, 1375, 600, 1399, 624));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 5002, 2125, 600, 2149, 624));
    SlogAt slog;
    slog.mX = 1059;
    slog.mY = 719;
    world.mSlogs.push_back(slog);
    // (and a Sloggie past them all, by the ledge he comes down from: got first as well)
    slog.mX = 2525;
    world.mSlogs.push_back(slog);
    const auto action = [&d](const std::string& name, StepKind kind, u32 entity, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects)
    {
        DomainStep step;
        step.mKind = kind;
        step.mEntity = entity;
        step.mOther = 1003;
        Goap::Action a;
        a.mName = name;
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(a);
    };
    action("Rescue Mudokon#2007 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 2007, {{Key::kRegion, 2}, {Key::Switch(42), 1}}, {{Key::Mud(2007), 1}, {Key::Switch(5), 1}});
    action("Rescue Mudokon#3003 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 3003, {{Key::kRegion, 6}, {Key::Switch(40), 1}, {Key::Switch(42), 1}}, {{Key::Mud(3003), 1}, {Key::Switch(5), 1}});
    action("Rescue Mudokon#5002 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 5002, {{Key::kRegion, 10}, {Key::Switch(28), 1}}, {{Key::Mud(5002), 1}});
    action("Rescue Mudokon#2007 via BirdPortal#1003", StepKind::eRescue, 2007, {{Key::kRegion, 47}}, {{Key::Mud(2007), 1}});
    action("Have the flying Slig of FlierSpawner#11006 pull Lever#2006 sw22 on", StepKind::eFlierPull, 11006, {{Key::kRegion, 13}}, {{Key::Switch(22), 1}, {Key::Switch(42), 1}});
    action("Have the flying Slig of FlierSpawner#11006 pull Lever#3002 sw21 on", StepKind::eFlierPull, 11006, {{Key::kRegion, 13}}, {{Key::Switch(21), 1}, {Key::Switch(40), 1}});
    action("Use Lever#5001 sw19 on", StepKind::eUse, 5001, {{Key::kRegion, 22}}, {{Key::Switch(28), 1}});
    action("Have Mudokon#3003 work Lever#3002 sw21 from 1337,720", StepKind::eUse, 3003, {{Key::kRegion, 6}}, {{Key::Switch(21), 1}});
    // (and one dropped already, on the floor under its pen: led with them)
    Entity dropped = MakeEntity(EntityKind::eMudokon, 4007, 1700, 600, 1724, 624);
    dropped.mLive = true;
    dropped.mLiveX = 1712;
    dropped.mLiveY = 720;
    world.mEntities.push_back(dropped);
    action("Rescue Mudokon#4007 via BirdPortal#1003", StepKind::eRescue, 4007, {{Key::kRegion, 6}}, {{Key::Mud(4007), 1}});
    Domain::PenGroup group;
    ASSERT_TRUE(Domain::PenDrops(d, world, group));
    ASSERT_EQ(group.mMuds, (std::vector<u32>{4007, 3003, 2007}));
    EXPECT_EQ(group.mLead, 2007u);
    EXPECT_EQ(group.mPortal, 1003u);
    const auto has = [](const std::vector<Goap::Fact>& facts, const Goap::Fact& f) { return std::find(facts.begin(), facts.end(), f) != facts.end(); };
    // (from where the one furthest right is had, with its trap door and the other's open, and the Slogs burst over)
    EXPECT_TRUE(has(group.mPre, {Key::kRegion, 6}));
    EXPECT_FALSE(has(group.mPre, {Key::kRegion, 2}));
    EXPECT_TRUE(has(group.mPre, {Key::Switch(40), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::Switch(42), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::PenSlogs(0), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::PenSlogs(1), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(2007), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(3003), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(4007), 1}));
    EXPECT_FALSE(has(group.mGives, {Key::Mud(5002), 1}));
    for (const Goap::Action& a : d.mActions)
    {
        const bool out = d.mSteps[a.mTag].mKind == StepKind::eRescue || a.mName.rfind("Have Mudokon#", 0) == 0;
        EXPECT_EQ(has(a.mPre, {Key::Switch(255), 7}), out) << a.mName;
    }
    // (with only one to be had: no group, and its own rescue once the Slogs are burst)
    Domain one;
    one.mSteps = d.mSteps;
    one.mActions = {d.mActions[0], d.mActions[4]};
    one.mActions[0].mPre.pop_back();
    EXPECT_FALSE(Domain::PenDrops(one, world, group));
    EXPECT_FALSE(has(one.mActions[0].mPre, {Key::Switch(255), 7}));
    EXPECT_TRUE(has(one.mActions[0].mPre, {Key::PenSlogs(0), 1}));
}

// Zulag 8's floor under the pens, cut down: the Slogs of 1059 (two) on the floor of 720 are a flying Slig's grenade targets as
// mines are, thrown at from over that floor; the Slogs of 1808 and one on the upper floor are not. Saving them in the
// Brewery's path 3, the levers on the floor of 620 between 850 and 2150 are the pens' (pulled once those Slogs are got).
TEST(BotFlierTargets, TheSlogsUnderThePensAreThrownAtAsMinesAre)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mPath = 3;
    in.mLines.push_back(Line(975, 720, 1300, 720, 0));
    in.mLines.push_back(Line(1500, 720, 2000, 720, 0));
    World world;
    world.mBrewery = true;
    for (const auto& [x, y] : std::vector<std::pair<s32, s32>>{{1059, 719}, {1090, 719}, {1808, 719}, {1050, 460}})
    {
        SlogAt slog;
        slog.mX = x;
        slog.mY = y;
        world.mSlogs.push_back(slog);
    }
    const std::vector<Domain::FlierTarget> targets = Domain::SlogTargets(in, world, 1059, 719);
    ASSERT_EQ(targets.size(), 2u);
    for (const Domain::FlierTarget& t : targets)
    {
        EXPECT_GE(t.mSlig, Domain::kSlogTarget);
        EXPECT_TRUE(t.mMine);
        EXPECT_EQ(t.mFloorY, 720);
        EXPECT_FALSE(t.mShots.empty());
    }
    EXPECT_NE(targets[0].mSlig, targets[1].mSlig);
    EXPECT_EQ(targets[0].mX, 1059);
    EXPECT_EQ(Domain::SlogTargets(in, world, 1808, 719).size(), 1u);
    EXPECT_TRUE(Domain::SlogTargets(in, world, 1400, 719).empty());
    // (none with a Mudokon in the blast: one dropped from the pen of 20 at 1712)
    Entity mud = MakeEntity(EntityKind::eMudokon, 4007, 1700, 600, 1724, 624);
    mud.mLive = true;
    mud.mLiveX = 1712;
    mud.mLiveY = 720;
    world.mEntities.push_back(mud);
    EXPECT_TRUE(Domain::SlogTargets(in, world, 1808, 719).empty());
    EXPECT_EQ(Domain::SlogTargets(in, world, 1059, 719).size(), 2u);
    // (the pens' levers)
    const Entity pen = MakeEntity(EntityKind::eLever, 2006, 875, 580, 952, 620);
    const Entity corridor = MakeEntity(EntityKind::eLever, 8001, 1150, 420, 1226, 460);
    EXPECT_TRUE(Domain::IsPenLever(in, world, pen));
    EXPECT_FALSE(Domain::IsPenLever(in, world, corridor));
    in.mPath = 2;
    EXPECT_FALSE(Domain::IsPenLever(in, world, pen));
    in.mPath = 3;
    in.mSaves = false;
    EXPECT_FALSE(Domain::IsPenLever(in, world, pen));
}

// Zulag 8's way to the last pen, some 4,300 from the spawner: saving them in the Brewery's path 3 a flying Slig's way is looked
// for as far as 5,500; elsewhere as far as 4,000.
TEST(BotFlierTargets, AFlyingSligsWayGoesFurtherOnTheBrewerysPath3)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    // (in pieces, so that every screen along it is one of the path's)
    for (s32 x = 0; x < 5000; x += 250)
    {
        in.mLines.push_back(Line(x, 700, x + 250, 700, 0));
    }
    for (const s32 path : {2, 3})
    {
        in.mPath = path;
        World world;
        world.mBrewery = true;
        std::vector<std::pair<s32, s32>> corners;
        EXPECT_TRUE(Domain::FlierWay(in, false, 4800, 600, 1000, 600, nullptr, corners, &world));
        EXPECT_EQ(Domain::FlierWay(in, false, 4800, 600, 100, 600, nullptr, corners, &world), path == 3);
    }
}

// The Brewery's path 20: the nearest Mudokon of his floor not following him is found; not one following, gone, a ring giver,
// on another floor or out of reach
TEST(BotTasks, TheStragglerOfAGroupIsTheNearestNotFollowing)
{
    World world;
    const auto mud = [&world](u32 id, s32 x, s32 y, bool following)
    {
        Entity e = MakeEntity(EntityKind::eMudokon, id, x - 12, y - 40, x + 12, y);
        e.mFollowing = following;
        e.mLive = true;
        e.mLiveX = x;
        e.mLiveY = y;
        world.mEntities.push_back(e);
    };
    mud(1015, 2537, 1260, true);
    mud(1012, 2512, 1260, true);
    mud(1017, 2562, 1260, false);
    mud(1013, 2537, 1260, false);
    world.mEntities.back().mGone = true;
    mud(1014, 2537, 880, false);
    mud(3006, 2520, 1260, false);
    world.mEntities.back().mRingGiver = true;
    mud(1018, 2900, 1260, false);
    const Entity* s = RescueTask::StragglerBy(world, world.mEntities[0], 2512, 1260, 250);
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->mId, 1017u);
    world.mEntities[2].mFollowing = true;
    EXPECT_EQ(RescueTask::StragglerBy(world, world.mEntities[0], 2512, 1260, 250), nullptr);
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

// Zulag 2, cut down: an electric wall of switch 8 on his floor inside the zone of an invisible switch that toggles 8 over
// and over while he is in it (InvisibleSwitch::VUpdate), so the wall is on and off by turns. Saving them in the Brewery, the
// way through it waits on nothing (the GoToTask times it) and a flying Slig's way is not kept from it (FlierBombTask
// waits for it to go off); elsewhere, or not saving them, it is a wall that switch 8 shuts as ever.
TEST(BotDomain, AnElectricWallAZoneTurnsOnAndOffIsCrossedWithNoSwitchInTheBrewery)
{
    for (const bool brewery : {false, true})
    {
        for (const bool saves : {false, true})
        {
            NavInput in;
            in.mIsAe = true;
            in.mSaves = saves;
            in.mZulag2 = brewery;
            in.mLines.push_back(Line(0, 100, 400, 100, 0));
            NavFeature wall = Feature(FeatureKind::eBarrier, 200, 80, 224, 104);
            wall.mSwitch = 8;
            wall.mBeam = true;
            wall.mStartClosed = true;
            in.mFeatures.push_back(wall);
            NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 20, 400, 150);
            zone.mSwitch = 8;
            zone.mA = 2;
            zone.mAnyScale = true;
            in.mFeatures.push_back(zone);
            NavGraph g;
            g.Build(in);
            const bool cycled = brewery && saves;
            EXPECT_EQ(Domain::ZoneCycled(g, 8, 212, 100), cycled);
            World world;
            const Domain domain = Domain::Build(g, world, g.NodeAt(37, 100, false), nullptr, false, saves);
            bool wants8 = false;
            for (const Goap::Action& a : domain.mActions)
            {
                wants8 = wants8 || std::find_if(a.mPre.begin(), a.mPre.end(), [](const Goap::Fact& f) { return f.mKey == Key::Switch(8); }) != a.mPre.end();
            }
            EXPECT_EQ(wants8, !cycled) << domain.Text();
            // (the flying Slig's gates: the wall, shut now, only where it is not on and off by turns)
            EXPECT_EQ(Domain::FlierGates(g.Input(), false, &world).size(), cycled ? 0u : 1u);
            EXPECT_EQ(FartFlight::Gates(in, false, &world).size(), 1u);
        }
    }
}

// Zulag 2's pair, cut down: two Mudokons on a trap door (switch 7) on a ledge that only a floor he can't get to leads onto.
// In the Brewery, saving them, each is rescued from the floor under the trap door, once it is open; not elsewhere.
TEST(BotDomain, AMudokonOnATrapDoorOfALedgeOutOfHisReachIsRescuedFromUnderItInTheBrewery)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mZulag2 = true;
    // His floor, the Mudokon's ledge 100 over it, and the floor 80 over the ledge that drops onto it
    // (the trap door at 125..175 is the ledge's floor there, as GameView has it)
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    in.mLines.push_back(Line(75, 100, 125, 100, 0));
    in.mLines.push_back(Line(175, 100, 250, 100, 0));
    in.mLines.push_back(Line(225, 20, 400, 20, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 125, 100, 175, 120);
    trap.mSwitch = 7;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 abe = g.NodeAt(337, 200, false);
    ASSERT_GE(abe, 0);
    for (const bool brewery : {false, true})
    {
        World world;
        world.mBrewery = brewery;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10, 138, 80, 162, 104));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 20, 325, 180, 349, 204);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const Domain domain = Domain::Build(g, world, abe, nullptr, false, true);
        bool fromBelow = false;
        bool open = false;
        for (const Goap::Action& a : domain.mActions)
        {
            // (not the chant from the portal's screen, which is had from anywhere on it)
            if (domain.mSteps[a.mTag].mKind != StepKind::eRescue || domain.mSteps[a.mTag].mEntity != 10u || a.mName.find("by a chant") != std::string::npos)
            {
                continue;
            }
            fromBelow = fromBelow || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, domain.mRegions[abe] + 1}) != a.mPre.end();
            open = open || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(7), 1}) != a.mPre.end();
        }
        EXPECT_EQ(fromBelow, brewery) << domain.Text();
        EXPECT_TRUE(open) << domain.Text();
    }
}

// Zulag 2's lever of switch 4, cut down: a lever on no floor of his, out in the air, that a spawner's flying Slig flies to.
// In the Brewery, saving them, the flying Slig pulls it for him; not elsewhere.
TEST(BotFlierTargets, ALeverOnNoFloorOfHisIsPulledByAFlyingSligInTheBrewery)
{
    NavGraph g;
    NavInput column = FlierColumn();
    column.mZulag2 = true;
    g.Build(column);
    for (const bool brewery : {false, true})
    {
        World world;
        world.mBrewery = brewery;
        world.mEntities.push_back(MakeEntity(EntityKind::eFlierSpawner, 2001, 188, 600, 212, 624));
        Entity lever = MakeEntity(EntityKind::eLever, 5, 300, 236, 376, 260);
        lever.mSwitch = 9;
        world.mEntities.push_back(lever);
        const Domain domain = Domain::Build(g, world, g.NodeAt(12, 700, false), nullptr, false, true);
        bool pulled = false;
        bool own = false;
        for (const Goap::Action& a : domain.mActions)
        {
            const DomainStep& step = domain.mSteps[a.mTag];
            own = own || (step.mKind == StepKind::eUse && step.mEntity == 5u);
            if (step.mKind == StepKind::eFlierPull && step.mEntity == 2001u && step.mOther == 5u)
            {
                pulled = true;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(9), 1}), a.mEffects.end());
                EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(9), 0}), a.mPre.end());
            }
        }
        EXPECT_FALSE(own);
        EXPECT_EQ(pulled, brewery) << domain.Text();
    }
}

// Zulag 2's rows of mines, cut down: two mines 25 apart on the ledge. A grenade's blast at one sets off the other
// (AirExplosion, Mine::VTakeDamage): in the Brewery, saving them, the flying Slig's bombing of either gives both.
TEST(BotFlierTargets, AFlyingSligsGrenadeAtAMineSetsOffTheMineByItInTheBrewery)
{
    NavGraph g;
    NavInput column = FlierColumn();
    column.mZulag2 = true;
    g.Build(column);
    for (const bool brewery : {false, true})
    {
        World world;
        world.mBrewery = brewery;
        world.mEntities.push_back(MakeEntity(EntityKind::eFlierSpawner, 2001, 188, 600, 212, 624));
        world.mEntities.push_back(MakeEntity(EntityKind::eMine, 4000, 100, 420, 124, 444));
        world.mEntities.push_back(MakeEntity(EntityKind::eMine, 4001, 125, 420, 149, 444));
        // (the second none to be thrown at itself: what it gives is the first's blast only)
        world.mNoBomb.insert(4001);
        const Domain domain = Domain::Build(g, world, g.NodeAt(12, 700, false), nullptr, false, true);
        bool bombs = false;
        bool both = false;
        for (const Goap::Action& a : domain.mActions)
        {
            if (domain.mSteps[a.mTag].mKind != StepKind::eFlierBomb)
            {
                continue;
            }
            const auto gives = [&a](u32 id) { return std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(World::HazardSwitch(id)), 1}) != a.mEffects.end(); };
            bombs = bombs || gives(4000) || gives(4001);
            both = both || (gives(4000) && gives(4001));
        }
        EXPECT_TRUE(bombs) << domain.Text();
        EXPECT_EQ(both, brewery) << domain.Text();
    }
}

// Zulag 2's row of three mines, cut down: of the running jumps back over it, the one that runs onto a mine first waits on
// that mine and another clears it. In the Brewery, saving them, both are kept, so the way back waits on no mine.
TEST(BotDomain, AWayOverMinesThatWaitsOnNoneIsKeptBesideOneThatDoesInTheBrewery)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mZulag2 = true;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    World world;
    world.mBrewery = true;
    for (s32 i = 0; i < 3; i++)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, 400 + i * 25, 80, 424 + i * 25, 104);
        mine.mSwitch = World::HazardSwitch(2000 + i);
        in.mFeatures.push_back(mine);
        Entity m = MakeEntity(EntityKind::eMine, 2000 + i, 400 + i * 25, 80, 424 + i * 25, 104);
        m.mSwitch = World::HazardSwitch(m.mId);
        world.mEntities.push_back(m);
    }
    NavGraph g;
    g.Build(in);
    const s32 abe = g.NodeAt(712, 100, false);
    ASSERT_GE(abe, 0);
    const Domain domain = Domain::Build(g, world, abe, nullptr, false, true);
    const s32 left = domain.mRegions[g.NodeAt(212, 100, false)] + 1;
    const s32 right = domain.mRegions[abe] + 1;
    bool clean = false;
    for (const Goap::Action& a : domain.mActions)
    {
        if (domain.mSteps[a.mTag].mKind == StepKind::eCross && a.mPre.size() == 1 && a.mPre[0] == Goap::Fact{Key::kRegion, right} &&
            std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kRegion, left}) != a.mEffects.end())
        {
            clean = true;
        }
    }
    EXPECT_TRUE(clean) << domain.Text();
}

// Zulag 2's take-over place, cut down: a spawner at the left end of a track three screens long, a shadow on its own screen
// and two further along. Saving them in Zulag 2, its flying Slig is taken over from the hidden cell furthest from it
// sideways, off its screen ("run left from the flying Sligs ... possess a flying Slig from safety here"); elsewhere from the
// first hidden cell, the one on its screen.
TEST(BotFlierTargets, AFlyingSligIsTakenOverFromTheFurthestShadowInZulag2)
{
    for (const bool zulag2 : {false, true})
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = true;
        in.mZulag2 = zulag2;
        in.mLines.push_back(Line(0, 200, 1100, 200, 0));
        in.mLines.push_back(Line(100, 100, 800, 100, 8));
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 25, 100, 150, 210));
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 450, 100, 600, 210));
        in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 800, 100, 950, 210));
        NavGraph g;
        g.Build(in);
        World world;
        const Entity spawner = MakeEntity(EntityKind::eFlierSpawner, 7002, 88, 88, 112, 112);
        world.mEntities.push_back(spawner);
        const std::vector<u8> reach(g.Nodes().size(), 1);
        const s32 spot = Domain::FlierSpot(g, world, spawner, reach);
        ASSERT_GE(spot, 0);
        EXPECT_TRUE(g.Nodes()[spot].mHidden);
        if (zulag2)
        {
            EXPECT_EQ(g.Nodes()[spot].mX, 912);
        }
        else
        {
            EXPECT_EQ(g.CameraOf(g.Nodes()[spot].mX, 195), 0);
        }
    }
}

// Zulag 2's spawners of switch 6, cut down: the timer turns 6 on and off again, and the flying Slig it let out is about.
// Saving them in Zulag 2, the spawner is not written off while that one is out: it is still the one to take over.
TEST(BotFlierTargets, ASpawnerTurnedOffAgainWithItsFlyingSligOutIsStillUsedInZulag2)
{
    NavGraph g;
    NavInput column = FlierColumn();
    column.mZulag2 = true;
    g.Build(column);
    for (const bool out : {false, true})
    {
        World world;
        world.mBrewery = true;
        Entity spawner = MakeEntity(EntityKind::eFlierSpawner, 2001, 188, 600, 212, 624);
        spawner.mSwitch = 6;
        world.mEntities.push_back(spawner);
        Entity lever = MakeEntity(EntityKind::eLever, 5, 300, 236, 376, 260);
        lever.mSwitch = 9;
        world.mEntities.push_back(lever);
        if (out)
        {
            FlierAt f;
            f.mX = 200;
            f.mY = 500;
            world.mFliers.push_back(f);
        }
        const Domain domain = Domain::Build(g, world, g.NodeAt(12, 700, false), nullptr, false, true);
        bool pulled = false;
        for (const Goap::Action& a : domain.mActions)
        {
            pulled = pulled || (domain.mSteps[a.mTag].mKind == StepKind::eFlierPull && domain.mSteps[a.mTag].mEntity == 2001u);
        }
        EXPECT_EQ(pulled, out) << domain.Text();
    }
}

// Zulag 2's last two rows of mines, cut down: the floor at 1240 with mines at 1975..2024 and 2100..2149. Saving them in
// Zulag 2 there are running jumps left over both at a run, 2237 to 2062 (off at 2162) and 2062 to 1937 (off at 2037);
// not elsewhere.
TEST(BotDomain, Zulag2HasRunningJumpsOverItsLastTwoRowsOfMines)
{
    for (const bool zulag2 : {false, true})
    {
        NavInput in;
        in.mIsAe = true;
        in.mSaves = true;
        in.mZulag2 = zulag2;
        in.mLines.push_back(Line(1600, 1240, 2600, 1240, 0));
        for (const s32 x : {1975, 2000, 2100, 2125})
        {
            NavFeature mine = Feature(FeatureKind::eHazard, x, 1220, x + 24, 1244);
            mine.mSwitch = World::HazardSwitch(static_cast<u32>(x));
            in.mFeatures.push_back(mine);
        }
        NavGraph g;
        g.Build(in);
        const auto has = [&g](s32 fromX, s32 toX, s32 takeoff)
        {
            for (const NavEdge& e : g.Edges())
            {
                if (e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mFrom].mX == fromX && g.Nodes()[e.mTo].mX == toX && e.mX == takeoff)
                {
                    return true;
                }
            }
            return false;
        };
        EXPECT_EQ(has(2237, 2062, 2162), zulag2);
        EXPECT_EQ(has(2062, 1937, 2037), zulag2);
    }
}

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

// (AE, saving them, the Brewery's Zulag 2: #2004 at 1837,1140 on the floor of 1800..1975, talked to from 3 to 5 half cells
// off: the only such cell, 1887, is past the screen's edge at 1875, so any screen will do; at 1812 1862 is on its screen)
TEST(BotTasks, AMudokonIsTalkedToFromTheNextScreenWhenItsOwnHasNoPlace)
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

// AO save_all: the count a level's way out sets (KillUnsavedMuds) is not a Mudokon's death
TEST(BotDomain, AnAoLevelsWayOutWritingOffTheOnesLeftIsNoMudokonsDeath)
{
    // the Stock Yards' path 6: 28 to kill less the rescued
    EXPECT_TRUE(Domain::AoWrittenOff(28, 2, 0, 26));
    EXPECT_TRUE(Domain::AoWrittenOff(28, 27, 0, 1));
    // one more after that is a death; so is one in a path without the TLV; all saved is nothing
    EXPECT_FALSE(Domain::AoWrittenOff(28, 2, 26, 27));
    EXPECT_FALSE(Domain::AoWrittenOff(0, 2, 0, 26));
    EXPECT_FALSE(Domain::AoWrittenOff(28, 2, 0, 1));
    EXPECT_FALSE(Domain::AoWrittenOff(28, 28, 0, 0));
}

TEST(BotLevel, ARewindTakesBackTheLevelsComeIntoSince)
{
    std::set<s32> been{1, 5, 7}; // 1: from the profile (no frame), 5 at f=100, 7 at f=900
    std::map<s32, u32> at{{5, 100}, {7, 900}};
    ::Bot::Bot::ForgetLevelsSince(been, at, 500);
    EXPECT_EQ(been, (std::set<s32>{1, 5}));
    EXPECT_EQ(at.count(7), 0u);
    // and the way into it is a way out of the level again
    PathSummary a;
    a.mPath = 20;
    a.mExits = {{5, 19}, {7, 6}};
    PathSummary b;
    b.mPath = 19;
    b.mExits = {{5, 20}};
    LevelGraph g;
    g.Build(5, {a, b}, been);
    EXPECT_EQ(g.Distance(20), 0);
    EXPECT_EQ(g.Distance(19), 1);
    // (with 7 still "been in" path 20 had no way out: the stuck)
    LevelGraph stale;
    stale.Build(5, {a, b}, std::set<s32>{1, 5, 7});
    EXPECT_EQ(stale.Distance(20), -1);
}

TEST(BotLevel, ABlankSaveKeepsTheLevelsBeenIn)
{
    ::Bot::BotMemory now;
    now.mLevelsBeen = {1, 2, 3};
    now.mLevelBeenAt = {{2, 100}, {3, 900}};
    ::Bot::BotMemory put;
    ::Bot::Bot::KeepLevelsBeen(put, now, false);
    EXPECT_EQ(put.mLevelsBeen, (std::set<s32>{1, 2, 3}));
    EXPECT_EQ(put.mLevelBeenAt, now.mLevelBeenAt);
    ::Bot::Bot::ForgetLevelsSince(put.mLevelsBeen, put.mLevelBeenAt, 500);
    EXPECT_EQ(put.mLevelsBeen, (std::set<s32>{1, 2}));
    PathSummary a;
    a.mPath = 20;
    a.mExits = {{1, 11}, {3, 8}};
    LevelGraph g;
    g.Build(3, {a}, put.mLevelsBeen);
    EXPECT_EQ(g.Distance(20), -1);
    LevelGraph open;
    open.Build(3, {a}, std::set<s32>{2, 3});
    EXPECT_EQ(open.Distance(20), 0);
    // (a save with memory wins)
    ::Bot::BotMemory put2;
    put2.mLevelsBeen = {1};
    ::Bot::Bot::KeepLevelsBeen(put2, now, true);
    EXPECT_EQ(put2.mLevelsBeen, (std::set<s32>{1}));
    EXPECT_TRUE(put2.mLevelBeenAt.empty());
}

// AO save_all: a Slig's beat turns at the left edge of its right bound
TEST(BotDomain, AnAoSligsBeatEndsShortOfItsRightBoundsLeftEdge)
{
    // RuptureFarms' path 16: bounds 6377..6401 and 6597..6621 (it turns at 6584); the other's 6574..6598 and 6748..6772
    Entity left = MakeEntity(EntityKind::eSlig, 7012, 6499, 294, 6523, 318);
    left.mBeatMin = 6377;
    left.mBeatMax = 6621;
    left.mBeatTurnMax = 6597;
    Entity right = MakeEntity(EntityKind::eSlig, 7011, 6699, 293, 6722, 317);
    right.mBeatMin = 6574;
    right.mBeatMax = 6772;
    right.mBeatTurnMax = 6748;
    // the trap door, two cells from 6598 (and as its TLV has it, 6623..6647)
    EXPECT_FALSE(Domain::AoBeatReaches(left, 6598, 6648));
    EXPECT_FALSE(Domain::AoBeatReaches(left, 6623, 6647));
    EXPECT_TRUE(Domain::AoBeatReaches(right, 6598, 6648));
    // a door left of its left bound's left edge: no
    EXPECT_FALSE(Domain::AoBeatReaches(right, 6500, 6570));
    // bounds not known: as before
    left.mBeatTurnMax = 0;
    EXPECT_TRUE(Domain::AoBeatReaches(left, 6598, 6648));
}

TEST(BotTasks, AnAoTrapDoorsLeverIsTimedByItsOwnSligOnly)
{
    EXPECT_TRUE(Bot::SligDropTask::Tracks(7011, 7011, true));
    EXPECT_FALSE(Bot::SligDropTask::Tracks(7012, 7011, true));
    EXPECT_TRUE(Bot::SligDropTask::Tracks(0, 7011, true));
    // AE and `any`: every Slig of the door's floor, as before
    EXPECT_TRUE(Bot::SligDropTask::Tracks(7012, 7011, false));
}

// AO save_all: the Mudokon's own way is wanted open where Abe has a way round
TEST(BotDomain, AnAoRescueWantsTheMudokonsOwnWayOpenWhereAbeHasAWayRound)
{
    // A floor with an electric wall on it (switch 26, on), and a ledge over it with a hoist at each end
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(0, 195, 1000, 195, 0));
    in.mLines.push_back(Line(240, 100, 615, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 250, 100, 274, 195));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 560, 100, 584, 195));
    // (AO's cells lie between 240 and 615 of each camera)
    NavFeature wall = Feature(FeatureKind::eBarrier, 400, 175, 424, 195);
    wall.mSwitch = 26;
    wall.mStartClosed = true;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1002, 500, 171, 524, 195));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1003, 290, 171, 314, 195);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const auto rescuePre = [&world](const NavGraph& nav, bool saves)
    {
        const Domain d = Domain::Build(nav, world, nav.NodeAt(512, 195, false), nullptr, false, saves);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Rescue Mudokon#1002 via", 0) == 0)
            {
                return a.mPre;
            }
        }
        return std::vector<Goap::Fact>{};
    };
    const Domain d = Domain::Build(g, world, g.NodeAt(512, 195, false), nullptr, false, true);
    ASSERT_GE(g.NodeAt(512, 195, false), 0) << g.Text();
    ASSERT_GE(g.NodeAt(302, 195, false), 0);
    ASSERT_EQ(d.mRegions[g.NodeAt(512, 195, false)], d.mRegions[g.NodeAt(302, 195, false)]) << g.Text();
    const std::vector<Goap::Fact> pre = rescuePre(g, true);
    if (pre.empty())
    {
        std::string names;
        for (const Goap::Action& a : d.mActions)
        {
            names += a.mName + "\n";
        }
        ADD_FAILURE() << names << g.Text();
    }
    ASSERT_FALSE(pre.empty());
    EXPECT_NE(std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(26), 1}), pre.end());
    // AO `any`, and AE: as before, nothing wanted of the wall
    const std::vector<Goap::Fact> any = rescuePre(g, false);
    EXPECT_EQ(std::find(any.begin(), any.end(), Goap::Fact{Key::Switch(26), 1}), any.end());
    NavInput ae = in;
    ae.mIsAe = true;
    NavGraph gae;
    gae.Build(ae);
    const std::vector<Goap::Fact> aePre = rescuePre(gae, true);
    EXPECT_EQ(std::find(aePre.begin(), aePre.end(), Goap::Fact{Key::Switch(26), 1}), aePre.end());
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

TEST(BotAoSaves, AMudokonOnItsPortalsFloorRunsToItAlone)
{
    EXPECT_TRUE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 346));
    EXPECT_FALSE(Domain::AoRunsToPortalAlone(4436, 346, 4436 + 640, 346));
    EXPECT_FALSE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 356));
    EXPECT_TRUE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 355));
}

// AO save_all, Stock Yards' path 6: a Mudokon on a floor he can't get to, working on its portal's floor, runs to the portal by
// itself when it opens: chanted for from the cell of his own floor nearest to him
TEST(BotAoSaves, AMudokonHeCantGetToIsChantedForFromHisSideInAo)
{
    std::string seen;
    const auto chants = [&seen](bool isAe, s32 mudY, s32& spotX, s32& abeX)
    {
        seen.clear();
        NavInput in;
        in.mIsAe = isAe;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 240;
        in.mLines.push_back(Line(250, 200, 330, 200, 0));
        in.mLines.push_back(Line(520, 100, 615, 100, 0));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 538, mudY - 20, 562, mudY));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 580, 80, 604, 100);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const s32 abe = g.NodeAt(262, 200, false);
        EXPECT_GE(abe, 0);
        abeX = abe >= 0 ? g.Nodes()[abe].mX : 0;
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        bool found = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#1007") == 0)
            {
                seen += "(action " + a.mName + ") ";
            }
            if (a.mName.find("Rescue Mudokon#1007") == 0 && a.mName.find(" by a chant from ") != std::string::npos)
            {
                found = true;
                spotX = g.Nodes()[d.mSteps[a.mTag].mEdge].mX;
                EXPECT_EQ(d.mRegions[d.mSteps[a.mTag].mEdge], d.mRegions[abe]);
                EXPECT_EQ(a.mPre[0].mKey, Key::kRegion);
            }
        }
        return found;
    };
    s32 spotX = 0;
    s32 abeX = 0;
    ASSERT_TRUE(chants(false, 100, spotX, abeX)) << seen;
    // The cell nearest to Abe, not to the portal
    EXPECT_EQ(spotX, abeX);
    // Not for one off its portal's floor
    EXPECT_FALSE(chants(false, 85, spotX, abeX));
    // AE as before: the cell nearest to the portal
    ASSERT_TRUE(chants(true, 100, spotX, abeX)) << seen;
    EXPECT_GT(spotX, abeX);
}

TEST(BotAoSaves, AMudokonThatDiesFourTimesWithHimElsewhereIsLost)
{
    EXPECT_FALSE(::Bot::Bot::AoMudDeathIsFate(3));
    EXPECT_TRUE(::Bot::Bot::AoMudDeathIsFate(4));
}

// AO save_all, RuptureFarms' path 15: a claw on the portal's screen zaps the chant: the rescue wants it blown up first
TEST(BotAoSaves, ARescueUnderALiveClawWantsTheClawGoneFirst)
{
    // 1: every Rescue action has the fact, 0: none has, -1: no rescue action at all
    const auto wantsClawGone = [](bool isAe, bool clawGone, bool otherScreen) -> int
    {
        NavInput in;
        in.mIsAe = isAe;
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
        Entity claw = MakeEntity(EntityKind::eSecurityOrb, 1020, otherScreen ? 700 : 300, 20, otherScreen ? 724 : 324, 44);
        claw.mGone = clawGone;
        world.mEntities.push_back(claw);
        const s32 abe = g.NodeAt(262, 200, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        const Goap::Fact blown{Key::Switch(World::HazardSwitch(1020)), 1};
        int with = 0;
        int without = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#1007") == 0)
            {
                (std::find(a.mPre.begin(), a.mPre.end(), blown) != a.mPre.end() ? with : without)++;
            }
        }
        return with + without == 0 ? -1 : (without == 0 ? 1 : (with == 0 ? 0 : 2));
    };
    EXPECT_EQ(wantsClawGone(false, false, false), 1);
    EXPECT_EQ(wantsClawGone(false, true, false), 0);
    EXPECT_EQ(wantsClawGone(false, false, true), 0);
    EXPECT_EQ(wantsClawGone(true, false, false), 0);
}

TEST(BotAoSaves, ASligWhoseBeatLeavesTheClawsScreenIsNotLured)
{
    EXPECT_GE(CountLureActions(false, true, 3100, 3582, false, false), 1);
    EXPECT_EQ(CountLureActions(false, true, 2630, 3582, false, false), 0);
    EXPECT_GE(CountLureActions(false, false, 2630, 3582, false, false), 1);
    EXPECT_EQ(CountLureActions(true, true, 3100, 3582, false, false), 0);
    EXPECT_EQ(CountLureActions(true, true, 2630, 3582, false, false), 0);
}

TEST(BotAoSaves, NoLureFromALedgeAnotherSligWalks)
{
    EXPECT_GE(CountLureActions(false, true, 3100, 3582, false, false), 1);
    EXPECT_EQ(CountLureActions(false, true, 3100, 3582, true, false), 0);
    EXPECT_GE(CountLureActions(false, false, 3100, 3582, true, false), 1);
    EXPECT_GE(CountLureActions(false, true, 3100, 3582, true, true), 1);
}

TEST(BotAoSaves, APairIsNotTakenOverFromACellLevelWithTheOneThatShoots)
{
    const auto at400 = [](const std::vector<s32>& ys)
    {
        return std::count(ys.begin(), ys.end(), 400);
    };
    EXPECT_EQ(at400(TakeOverCellYs(true, false)), 0);
    EXPECT_GE(at400(TakeOverCellYs(false, false)), 1);
    EXPECT_GE(at400(TakeOverCellYs(true, true)), 1);
}

TEST(BotAoSaves, TheSecondOfAPairIsWalkedOnToShootTheSligsOfTheNextScreens)
{
    const Domain d = PairOnScreens(true, false, false);
    const Goap::Action* next = PairShootsOn(d, "1005");
    ASSERT_NE(next, nullptr);
    const auto gives = [](const Goap::Action& act, u32 id)
    {
        return std::find(act.mEffects.begin(), act.mEffects.end(), Goap::Fact{Key::Mud(id), 2}) != act.mEffects.end();
    };
    EXPECT_TRUE(gives(*next, 2000));
    EXPECT_TRUE(gives(*next, 2001));
    EXPECT_TRUE(gives(*next, 1005));
    EXPECT_FALSE(gives(*next, 4004));
    // (the one two screens on: the one on the way there is shot too)
    const Goap::Action* far = PairShootsOn(d, "4004");
    ASSERT_NE(far, nullptr);
    EXPECT_TRUE(gives(*far, 1005));
    EXPECT_TRUE(gives(*far, 4004));
    // (not past one on the way that fires at a Slig taken over, nor over a gap in the floor, nor without Mudokons to save)
    EXPECT_EQ(PairShootsOn(PairOnScreens(true, true, false), "4004"), nullptr);
    EXPECT_EQ(PairShootsOn(PairOnScreens(true, false, true), "1005"), nullptr);
    EXPECT_EQ(PairShootsOn(PairOnScreens(false, false, false), "1005"), nullptr);
}

TEST(BotAoSaves, NotOntoAChaseSpawnersFloorFromAnotherScreenWhileItsSwitchIsOn)
{
    s32 abe = -1;
    s32 lever = -1;
    s32 below = -1;
    s32 belowOn = -1;
    const Goap::Fact clear{Key::Switch(World::ChaseSpawnSwitch(3005)), 1};
    const auto waits = [&clear](const Domain& d)
    {
        for (const Goap::Action& act : d.mActions)
        {
            if (std::find(act.mPre.begin(), act.mPre.end(), clear) != act.mPre.end())
            {
                return true;
            }
        }
        return false;
    };
    {
        const Domain d = ChaseSpawnerScreens(false, true, false, &abe, &lever, &below, &belowOn);
        EXPECT_NE(d.mRegions[abe], d.mRegions[lever]);
        EXPECT_TRUE(waits(d));
        EXPECT_FALSE(d.mStart.Has(clear));
        // (the floor under it is no matter)
        EXPECT_EQ(d.mRegions[below], d.mRegions[belowOn]);
    }
    {
        // (its switch off: the way is free)
        const Domain d = ChaseSpawnerScreens(false, false, false, &abe, &lever, &below, &belowOn);
        EXPECT_TRUE(d.mStart.Has(clear));
        // (and no region apart: nothing in a plan turns it back, and a crossing given up early would keep it shut)
        EXPECT_EQ(d.mRegions[abe], d.mRegions[lever]);
    }
    {
        // (nor with the Shrykull's power in hand: they are zapped as they come)
        const Domain d = ChaseSpawnerScreens(false, true, true, &abe, &lever, &below, &belowOn);
        EXPECT_TRUE(d.mStart.Has(clear));
        EXPECT_EQ(d.mRegions[abe], d.mRegions[lever]);
    }
    {
        // (nor when the rescues for a Shrykull portal set it off: they come with the power, its birds still in the air)
        const Domain d = ChaseSpawnerScreens(false, true, false, &abe, &lever, &below, &belowOn, 3276, true);
        EXPECT_TRUE(d.mStart.Has(clear));
    }
    {
        // (one on the far side of the screen is in front of him as he comes in: that way is left be)
        const Domain d = ChaseSpawnerScreens(false, true, false, &abe, &lever, &below, &belowOn, 3650);
        EXPECT_EQ(d.mRegions[abe], d.mRegions[lever]);
    }
    {
        // (AE's are left be)
        const Domain d = ChaseSpawnerScreens(true, true, false, &abe, &lever, &below, &belowOn);
        EXPECT_EQ(d.mRegions[abe], d.mRegions[lever]);
    }
}

// AO save_all, RuptureFarms' path 15: what failed four times from one spot is not gone back to from another floor, nor
// under the name of the next cell, until something in the world changes
TEST(BotAoSaves, WhatFailsFourTimesFromOneSpotIsLeftUntilSomethingChanges)
{
    using B = ::Bot::Bot;
    EXPECT_EQ(Domain::FailKey("Rescue Mudokon#18001 via BirdPortal#18002 by a chant from 6709,1174"),
              Domain::FailKey("Rescue Mudokon#18001 via BirdPortal#18002 by a chant from 6684,1174"));
    EXPECT_EQ(Domain::FailKey("Use Lever#4000 sw3 on"), "Use Lever#4000 sw3 on");
    B::SpotFail f;
    B::NoteSpotFail(f, 6709, 1174, 7);
    B::NoteSpotFail(f, 6709, 1174, 7);
    B::NoteSpotFail(f, 6684, 1174, 7);
    EXPECT_FALSE(B::SpotBanned(f, 7));
    B::NoteSpotFail(f, 6684, 1174, 7);
    EXPECT_TRUE(B::SpotBanned(f, 7));
    EXPECT_FALSE(B::SpotBanned(f, 8));
    B::NoteSpotFail(f, 6684, 1174, 8);
    EXPECT_EQ(f.mCount, 1);
    B::SpotFail g;
    for (int i = 0; i < 4; i++)
    {
        B::NoteSpotFail(g, i * 500, 1174, 7);
    }
    EXPECT_FALSE(B::SpotBanned(g, 7));
}

TEST(BotAoSaves, ForgivingWhatFailedIsSpentAfterFourTimesAtOneSpotWithNothingChanged)
{
    using B = ::Bot::Bot;
    B::SpotFail f;
    for (s32 i = 0; i < B::kSpotFails; i++)
    {
        EXPECT_TRUE(B::ForgiveAgain(f, 6509, 314, 7));
    }
    EXPECT_FALSE(B::ForgiveAgain(f, 6509, 314, 7));
    EXPECT_FALSE(B::ForgiveAgain(f, 6484, 314, 7)); // (about the same spot)
    EXPECT_TRUE(B::ForgiveAgain(f, 6509, 314, 8));  // (a switch set, a thing gone: a new count)
    B::SpotFail g;
    for (s32 i = 0; i < 10; i++)
    {
        EXPECT_TRUE(B::ForgiveAgain(g, i * 500, 314, 7)); // (from somewhere else each time)
    }
}

TEST(BotThrowArc, AKeptGrenadeFlightIsTheOneWorkedOut)
{
    for (const bool ae : {true, false})
    {
        NavInput in = BoomRooms();
        in.mIsAe = ae;
        NavGraph nav;
        nav.Build(in);
        const ThrowArc::Box orb{451, 1099, 475, 1123};
        const ThrowArc::Box other{500, 1150, 530, 1180};
        const std::vector<ThrowArc::Box> none;
        const std::vector<ThrowArc::Box> one{orb};
        const std::vector<ThrowArc::Box> two{orb, other};
        const std::vector<ThrowArc::Box> swapped{other, orb};
        const std::vector<const std::vector<ThrowArc::Box>*> offs{nullptr, &none, &one, &two, &swapped};
        for (s32 pass = 0; pass < 2; pass++)
        {
            for (s32 x0 = 37; x0 <= 687; x0 += 25)
            {
                for (s32 dx = -2; dx <= 2; dx += 2)
                {
                    for (const bool left : {false, true})
                    {
                        for (s32 k = 0; k < 4; k++)
                        {
                            for (const s32 fuse : {static_cast<s32>(ThrowArc::kFuse), 40})
                            {
                                for (const std::vector<ThrowArc::Box>* off : offs)
                                {
                                    const bool half = (x0 / 25) % 2 == 0;
                                    const auto kind = static_cast<ThrowSpot::Kind>(k);
                                    const ThrowArc::Flight own = ThrowArc::Grenade(nav.Input(), x0 + dx, 1240, half, left, kind, fuse, off, ae);
                                    ExpectSameFlight(ThrowArc::Grenade(nav, x0 + dx, 1240, half, left, kind, fuse, off, ae), own);
                                    ExpectSameFlight(ThrowArc::Grenade(nav, x0 + dx, 1240, half, left, kind, fuse, off, ae), own);
                                }
                            }
                        }
                    }
                }
            }
            if (pass == 0)
            {
                nav.DropGrenades();
            }
        }
    }
}

TEST(BotGrenadeTargets, TheTargetsWithKeptFlightsAreTheSame)
{
    World orbGone = BoomRoomsWorld();
    orbGone.mEntities[4].mGone = true;
    World sligGone = BoomRoomsWorld();
    sligGone.mEntities[1].mGone = true;
    const std::vector<World> worlds{BoomRoomsWorld(), orbGone, sligGone};
    for (const bool ae : {true, false})
    {
        NavInput in = BoomRooms();
        in.mIsAe = ae;
        NavGraph nav;
        nav.Build(in);
        for (const World& world : worlds)
        {
            const std::vector<Domain::GrenadeTarget> own = Domain::GrenadeTargets(nav.Input(), world);
            ExpectSameGrenadeTargets(Domain::GrenadeTargets(nav.Input(), world, &nav), own);
            ExpectSameGrenadeTargets(Domain::GrenadeTargets(nav.Input(), world, &nav), own);
            const std::vector<Domain::OrbTarget> ownOrbs = Domain::OrbTargets(nav.Input(), world);
            ExpectSameOrbTargets(Domain::OrbTargets(nav.Input(), world, &nav), ownOrbs);
            ExpectSameOrbTargets(Domain::OrbTargets(nav.Input(), world, &nav), ownOrbs);
        }
    }
}

TEST(BotZoneCycled, NoZoneOverHimNoCycle)
{
    NavInput in;
    in.mIsAe = true;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 100, 225, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 225, 100, 250, 120);
    trap.mSwitch = 22;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 20, 400, 212);
    zone.mSwitch = 22;
    zone.mA = 2;
    in.mFeatures.push_back(zone);
    NavFeature zone2 = Feature(FeatureKind::eSwitchZone, 100, 90, 150, 110);
    zone2.mSwitch = 9;
    zone2.mA = 2;
    in.mFeatures.push_back(zone2);
    NavFeature zone3 = Feature(FeatureKind::eSwitchZone, 100, 90, 150, 110);
    zone3.mSwitch = 30;
    zone3.mA = 1;
    in.mFeatures.push_back(zone3);
    NavGraph g;
    g.Build(in);
    bool any = false;
    for (s32 x = -20; x <= 430; x += 10)
    {
        for (s32 y = 0; y <= 260; y += 10)
        {
            const std::array<bool, 256> over = ::Bot::Bot::ZonesOver(in, x, y);
            for (s32 sw = 2; sw < 256; sw++)
            {
                if (Domain::ZoneCycled(g, sw, x, y))
                {
                    any = true;
                    EXPECT_TRUE(over[static_cast<std::size_t>(sw)]);
                }
            }
        }
    }
    EXPECT_TRUE(any);
}

TEST(BotAoSaves, AMudokonOnATrapDoorHasNoCellOfItsOwnLineBesideIt)
{
    NavGraph g;
    g.Build(TrapDoorFloor());
    const s32 on = g.NodeAt(7658, 313, false);
    const s32 beside = g.NodeAt(7633, 313, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(beside, 0);
    EXPECT_GE(g.Nodes()[on].mTrapDoor, 0);
    EXPECT_NE(g.Nodes()[on].mLine, g.Nodes()[beside].mLine);
}

TEST(BotAoSaves, AMudokonOnATrapDoorIsToldFromTheFloorBesideIt)
{
    NavGraph g;
    g.Build(TrapDoorFloor());
    const s32 on = g.NodeAt(7658, 313, false);
    const s32 beside = g.NodeAt(7633, 313, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(beside, 0);
    const s32 withAlt = GoToTask::TalkCamera(g, on, 1, 5, 0, g.Nodes()[beside].mLine);
    const s32 without = GoToTask::TalkCamera(g, on, 1, 5, 0, -1);
    EXPECT_GE(withAlt, 0);
    EXPECT_NE(withAlt, without);
}

TEST(BotAoSaves, NoTrapDoorIsOpenedUnderAMudokonNotYetSaved)
{
    int sets = 0;
    EXPECT_EQ(SwitchActionsWithoutTheMudokonSaved(false, true, 7646, &sets), 0);
    EXPECT_GT(sets, 0);
    EXPECT_GT(SwitchActionsWithoutTheMudokonSaved(false, true, 7700, &sets), 0);
    EXPECT_GT(SwitchActionsWithoutTheMudokonSaved(true, true, 7646, &sets), 0);
    EXPECT_GT(SwitchActionsWithoutTheMudokonSaved(false, false, 7646, &sets), 0);
}

TEST(BotAoSaves, ARescueByASligOfItsWayWantsItDeadFirst)
{
    const SligOfItsWay gone = RescueBySligOfItsWay(false, true, true, true, 0);
    EXPECT_EQ(gone.dead, 0);
    ASSERT_GE(gone.plain, 1);
    const SligOfItsWay with = RescueBySligOfItsWay(false, true, true, false, 0);
    EXPECT_TRUE(with.takeOver);
    EXPECT_GE(with.dead, 1);
    EXPECT_TRUE(with.deadHasFact);
    EXPECT_GE(with.plain, 1);
    EXPECT_EQ(with.plainCost, gone.plainCost + Domain::kPlainRescueSurcharge);
    // not a Slig of another screen
    EXPECT_EQ(RescueBySligOfItsWay(false, true, true, false, 1024).dead, 0);
    // not AE, not when not saving
    EXPECT_EQ(RescueBySligOfItsWay(true, true, true, false, 0).dead, 0);
    EXPECT_EQ(RescueBySligOfItsWay(false, false, true, false, 0).dead, 0);
}

TEST(BotAoSaves, ARescueByASligNothingKillsStaysAsItWas)
{
    const SligOfItsWay without = RescueBySligOfItsWay(false, true, false, false, 0);
    const SligOfItsWay gone = RescueBySligOfItsWay(false, true, false, true, 0);
    EXPECT_FALSE(without.takeOver);
    EXPECT_EQ(without.dead, 0);
    EXPECT_EQ(without.plainCost, gone.plainCost);
}

TEST(BotAoSaves, AnArmedChaserOnARescuesWayIsShotFirstByTheSligThatPullsTheLever)
{
    const ArmedChaserResult on = ArmedChaserRescue({});
    EXPECT_TRUE(on.pullKills) << on.names;
    EXPECT_TRUE(on.rescueWants);
    // (off, set by the zone the Slig is taken over from: the same)
    ArmedChaserCase zone;
    zone.switchOn = false;
    zone.zone = true;
    const ArmedChaserResult z = ArmedChaserRescue(zone);
    EXPECT_TRUE(z.pullKills);
    EXPECT_TRUE(z.rescueWants);
    // (off, and nothing sets it: it never comes out)
    ArmedChaserCase off;
    off.switchOn = false;
    const ArmedChaserResult o = ArmedChaserRescue(off);
    EXPECT_FALSE(o.pullKills);
    EXPECT_FALSE(o.rescueWants);
    // (not one that comes out asleep or on patrol, and not AE)
    ArmedChaserCase still;
    still.chase = false;
    EXPECT_FALSE(ArmedChaserRescue(still).pullKills);
    EXPECT_FALSE(ArmedChaserRescue(still).rescueWants);
    ArmedChaserCase ae;
    ae.isAe = true;
    EXPECT_FALSE(ArmedChaserRescue(ae).pullKills);
}

TEST(BotGrenadeTargets, AnAoSpawnersSligThatIsOutIsOneForAGrenadeDownOntoTheFloorItDropsTo)
{
    SpawnedSligWorld w;
    MakeSpawnedSligWorld(w, true, false, false);
    EXPECT_TRUE(Domain::SpawnerOut(w.in, w.world, 1));
    EXPECT_FALSE(Domain::SpawnerOut(w.in, w.world, 0));
    EXPECT_EQ(Domain::SpawnerFloorY(w.in, w.world.mEntities[1]), 1174);
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(w.in, w.world);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].mSlig, 18010u);
    EXPECT_EQ(targets[0].mFloorY, 1174);
    ASSERT_FALSE(targets[0].mShots.empty());
    for (const Domain::GrenadeShot& shot : targets[0].mShots)
    {
        // (from the screen above, and in after it)
        EXPECT_TRUE(shot.mOffScreen);
        EXPECT_EQ(shot.mY, 791);
        EXPECT_LE(std::abs(shot.mLandX - 6511), Domain::kGrenadeSure - 15);
    }
    // (with the nav graph: only from where there is a way in after it, out of its blast)
    NavGraph g;
    g.Build(w.in);
    const std::vector<Domain::GrenadeTarget> walked = Domain::GrenadeTargets(w.in, w.world, &g);
    ASSERT_EQ(walked.size(), 1u);
    ASSERT_FALSE(walked[0].mShots.empty());
    for (const Domain::GrenadeShot& shot : walked[0].mShots)
    {
        const s32 from = g.NodeAt(shot.mX, shot.mY, false, 12);
        ASSERT_GE(from, 0);
        EXPECT_GE(Domain::WayOntoScreen(g, from, g.CameraOf(6511, 1169), false, shot.mLandX), 0);
    }
    // Not with its switch off (it never comes out), nor its Slig dead, nor AE's
    SpawnedSligWorld off;
    MakeSpawnedSligWorld(off, false, false, false);
    EXPECT_FALSE(Domain::SpawnerOut(off.in, off.world, 1));
    EXPECT_TRUE(Domain::GrenadeTargets(off.in, off.world).empty());
    SpawnedSligWorld dead;
    MakeSpawnedSligWorld(dead, true, true, false);
    EXPECT_TRUE(Domain::GrenadeTargets(dead.in, dead.world).empty());
    SpawnedSligWorld ae;
    MakeSpawnedSligWorld(ae, true, false, true);
    EXPECT_FALSE(Domain::SpawnerOut(ae.in, ae.world, 1));
}

TEST(BotAoSaves, AChantFromTheFloorASpawnersSligThatIsOutDropsOntoWantsItDeadFirst)
{
    SpawnedSligWorld w;
    MakeSpawnedSligWorld(w, true, false, false);
    NavGraph g;
    g.Build(w.in);
    const s32 floor = g.NodeAt(6637, 1174, false);
    const s32 ledge = g.NodeAt(6537, 791, false);
    ASSERT_GE(floor, 0);
    ASSERT_GE(ledge, 0);
    EXPECT_EQ(Domain::SpawnedSligsLevel(g, w.world, g.Nodes()[floor]), std::vector<u32>{18010u});
    // (not the ledge over it, on another screen)
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, w.world, g.Nodes()[ledge]).empty());
    // (nor with it seen about: that is the Slig itself, told as such; nor asleep; nor with its switch off)
    World seen = w.world;
    seen.mEntities[1].mLive = true;
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, seen, g.Nodes()[floor]).empty());
    World asleep = w.world;
    asleep.mEntities[1].mState = 1;
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, asleep, g.Nodes()[floor]).empty());
    World off = w.world;
    off.mSwitches[60] = 0;
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, off, g.Nodes()[floor]).empty());
}

// AO: a chant from a cell in the zone that lets a spawner's Slig out onto that floor, its switch still off: that Slig dead
// first too (standing there lets it out). The Rupture Farms return's path 15, the zone of 60 under the four spawners by #18022:
// "Four other Sligs fall from the sky and kill you"; planned first from the way in, he died there over a hundred times.
TEST(BotAoSaves, AChantFromTheZoneThatLetsASpawnersSligOutOntoItsFloorWantsItDeadFirst)
{
    SpawnedSligWorld w;
    MakeSpawnedSligWorld(w, false, false, false);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 6600, 1129, 6700, 1181);
    zone.mSwitch = 60;
    w.in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(w.in);
    const s32 in = g.NodeAt(6637, 1174, false);
    const s32 out = g.NodeAt(6537, 1174, false);
    ASSERT_GE(in, 0);
    ASSERT_GE(out, 0);
    EXPECT_EQ(Domain::SpawnedSligsLevel(g, w.world, g.Nodes()[in]), std::vector<u32>{18010u});
    // (out of the zone: as before, nothing while it is not out)
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, w.world, g.Nodes()[out]).empty());
    // (its Slig dead: nothing)
    World dead = w.world;
    dead.mEntities[1].mGone = true;
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, dead, g.Nodes()[in]).empty());
}

TEST(BotAoSaves, ARescueOnTheFloorOfASpawnersSligThatIsOutWantsItDeadFirst)
{
    const auto wants = [](bool switchOn)
    {
        SpawnedSligWorld w;
        MakeSpawnedSligWorld(w, switchOn, false, false);
        w.world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 18022, 6688, 1150, 6712, 1174));
        w.world.mTlvs.push_back(&w.none);
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 18021, 6438, 1150, 6462, 1174);
        portal.mRescuePortal = true;
        w.world.mEntities.push_back(portal);
        w.world.mTlvs.push_back(&w.none);
        w.world.mRocks = 1;
        NavGraph g;
        g.Build(w.in);
        const s32 abe = g.NodeAt(6537, 791, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, w.world, abe, nullptr, false, true);
        const Goap::Fact dead{Key::Mud(18010), 2};
        bool want = false;
        std::string names;
        for (const Goap::Action& a : d.mActions)
        {
            names += a.mName + "\n";
            want = want || (a.mName.rfind("Rescue Mudokon#18022", 0) == 0 && std::find(a.mPre.begin(), a.mPre.end(), dead) != a.mPre.end());
        }
        return std::make_pair(want, names);
    };
    const auto on = wants(true);
    EXPECT_TRUE(on.first) << on.second;
    EXPECT_FALSE(wants(false).first);
}

TEST(BotAoSaves, ASligThatChasesIsLuredUnderWhatALeverDrops)
{
    const Domain d = BuildLureDomain(LureOptions());
    ASSERT_EQ(CountLuresUnder(d), 1);
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Lure Slig#7000 under Dropper#6000", 0) == 0)
        {
            const DomainStep& step = d.mSteps[a.mTag];
            EXPECT_EQ(step.mKind, StepKind::eLureSlig);
            EXPECT_EQ(step.mLever2, 6002u);
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(7000), 2}), a.mEffects.end());
            ASSERT_GE(step.mTarget, 1u);
        }
    }
    LureOptions o;
    o.chase = 0;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.wait = 0;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.state = 1;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.zone = false;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.leverX = 7797;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.dropGone = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.switchOn = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.isAe = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.saves = false;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
}

TEST(BotAoSaves, ASligWhoseBeatGoesUnderTheThingIsNotLuredThere)
{
    LureOptions o;
    o.beatMin = 7700;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
}

TEST(BotAoSaves, ALuredSligIsDeadBeforeTheRescuesItsWayGoesBy)
{
    LureOptions o;
    o.rescue = true;
    const Domain d = BuildLureDomain(o);
    int dead = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Rescue Mudokon#7017", 0) == 0 && a.mName.find(" dead first") != std::string::npos)
        {
            dead++;
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(7000), 2}), a.mPre.end());
        }
    }
    EXPECT_GE(dead, 1);
}

TEST(BotAoSaves, ALeverAndItsSelfClosingTrapDoorAreOneStepInAo)
{
    int joined = 0;
    int plain = 0;
    CountTimedDoor(false, true, &joined, &plain);
    EXPECT_GE(joined, 1);
    EXPECT_GE(plain, 1);
    CountTimedDoor(true, true, &joined, &plain);
    EXPECT_GE(joined, 1);
    EXPECT_EQ(plain, 0);
    CountTimedDoor(false, false, &joined, &plain);
    EXPECT_EQ(joined, 0);
}

TEST(BotAoSaves, AZonesChaserOverALeversTrapDoorIsTakenOverAndBurstBeforeTheLever)
{
    const ChaserDoorResult r = ChaserOverTrapDoor(false, false);
    ASSERT_TRUE(r.through) << r.names;
    EXPECT_TRUE(r.throughWantsDead) << r.names;
    ASSERT_NE(r.burst, nullptr) << r.names;
    EXPECT_EQ(r.burstKind, StepKind::eZone);
    EXPECT_EQ(r.burstEntity, 3005u);
    EXPECT_TRUE(r.chantOnLedge);
    // (past the zone, on the spawner's side, only with it dead: walked past alive, it was let out onto him and he went on west)
    EXPECT_TRUE(r.ledgeApart);
    EXPECT_NE(std::find(r.burst->mEffects.begin(), r.burst->mEffects.end(), Goap::Fact{Key::Switch(World::ChaseZoneSwitch(3005)), 1}), r.burst->mEffects.end());
    EXPECT_NE(std::find(r.burst->mEffects.begin(), r.burst->mEffects.end(), Goap::Fact{Key::Switch(World::ChaseSpawnSwitch(3005)), 1}), r.burst->mEffects.end());
    EXPECT_NE(std::find(r.burst->mPre.begin(), r.burst->mPre.end(), Goap::Fact{Key::Switch(172), 0}), r.burst->mPre.end());
    // (its switch on already: the zone lets nothing out, as before)
    const ChaserDoorResult on = ChaserOverTrapDoor(false, true);
    EXPECT_FALSE(on.throughWantsDead);
    EXPECT_FALSE(on.ledgeApart);
    EXPECT_EQ(on.burst, nullptr);
    // (AE's are left be)
    // (the ledge is apart in AE all the same, by the trap door's floor: no matter here)
    const ChaserDoorResult ae = ChaserOverTrapDoor(true, false);
    EXPECT_FALSE(ae.throughWantsDead);
    EXPECT_EQ(ae.burst, nullptr);
}

// AO save_all, the Board Room's path 6: the zone of switch 66 under the chase spawners of 1196 and 1245 on 234, with nothing that
// takes their Slig over as it comes. The zone's guard is the other half of that take-over; with none, it shut the floor past
// the zone for good, the only way to the end with it, and he went back and forth between paths 6 and 11 till he was stuck.
TEST(BotAoSaves, AChaseZonesGuardWithNothingThatDealsWithItsSligIsLeftOpen)
{
    // (no ledge for it to come out onto and be taken over from: nothing deals with it)
    const ChaserDoorResult none = ChaserOverTrapDoor(false, false, false);
    EXPECT_EQ(none.burst, nullptr) << none.names;
    EXPECT_TRUE(none.guardOpen);
    // (with the take-over there, the guard waits for it)
    const ChaserDoorResult with = ChaserOverTrapDoor(false, false);
    ASSERT_NE(with.burst, nullptr) << with.names;
    EXPECT_FALSE(with.guardOpen);
}

TEST(BotAoSaves, ALeverByTheGapBetweenTwoCamerasIsPulledFromItsOtherSide)
{
    NavGraph g;
    g.Build(AoZulag3Door1(false, true));
    const World world = AoZulag3Door1World();
    const s32 gap = g.NodeAt(1264, 316, false);
    ASSERT_GE(gap, 0);
    EXPECT_TRUE(Domain::AoGapCell(g, gap));
    EXPECT_FALSE(Domain::AoGapCell(g, g.NodeAt(1289, 316, false)));
    bool left = false;
    EXPECT_EQ(Domain::UseNode(g, world.mEntities[0], &left), g.NodeAt(1314, 316, false));
    EXPECT_TRUE(left);
    // (AE has no gaps)
    NavInput ae = AoZulag3Door1(false, true);
    ae.mIsAe = true;
    NavGraph h;
    h.Build(ae);
    EXPECT_FALSE(Domain::AoGapCell(h, h.NodeAt(1264, 316, false)));
}

TEST(BotAoSaves, SligsATrapDoorDropsAliveOntoTheLeversFloorAreForATakenOverSligToShootNotDropsOfHis)
{
    for (const bool deep : {false, true})
    {
        NavGraph g;
        g.Build(AoZulag3Door1(deep, true));
        const World world = AoZulag3Door1World(deep);
        EXPECT_EQ(Domain::AoTrapDropDepth(g, 0) <= 180, !deep);
        s32 door = -1;
        const std::vector<u32> alive = Domain::AoLeverDropsAlive(g, world, world.mEntities[0], g.NodeAt(1314, deep ? 716 : 316, false), &door);
        EXPECT_EQ(alive, deep ? std::vector<u32>{} : (std::vector<u32>{2006, 2015}));
        EXPECT_EQ(door, deep ? -1 : 0);
        const Domain d = Domain::Build(g, world, g.NodeAt(1314, deep ? 716 : 316, false), nullptr, false, true);
        int drops = 0;
        for (const Goap::Action& a : d.mActions)
        {
            drops += a.mName.rfind("Drop Slig#", 0) == 0 ? 1 : 0;
        }
        EXPECT_EQ(drops > 0, deep);
    }
}

// AO save_all: the lever of a self-closing trap door is pressed for a Slig walking onto it so that the door opens with the Slig
// over it: the lever's noise as it is pulled stops a walking Slig where it is (AO Lever::VUpdate, Slig::Brain_Walking), so
// one pulled for too far off stops short and turns back. RuptureFarms return's path 12: pressed for #2012 at 1452 walking
// right, four cells off the door of 1552..1576, it stopped at 1514 each time, 22 pulls, and #1003 was given up.
TEST(BotAoSaves, ATrapDoorLeverIsPulledForASligSoItOpensWithTheSligOverIt)
{
    using ::Bot::ClearSligTask;
    const s32 lead = ClearSligTask::SligWalkPixels(18);
    EXPECT_EQ(lead, 49);
    // (four cells off, walking onto it: the door opens with it at 1501, short of it)
    EXPECT_FALSE(ClearSligTask::DropPullNow(1452, false, 1552, 1576, lead));
    EXPECT_FALSE(ClearSligTask::DropPullNow(1480, false, 1552, 1576, lead));
    // (two cells off: it is at the door's edge or on it as it opens)
    EXPECT_TRUE(ClearSligTask::DropPullNow(1505, false, 1552, 1576, lead));
    EXPECT_TRUE(ClearSligTask::DropPullNow(1520, false, 1552, 1576, lead));
    // (on the door already, walking on: off it by the time it opens)
    EXPECT_FALSE(ClearSligTask::DropPullNow(1560, false, 1552, 1576, lead));
    // (the same from the right)
    EXPECT_TRUE(ClearSligTask::DropPullNow(1614, true, 1552, 1576, lead));
    EXPECT_FALSE(ClearSligTask::DropPullNow(1676, true, 1552, 1576, lead));
    EXPECT_FALSE(ClearSligTask::DropPullNow(1560, true, 1552, 1576, lead));
    // (walking away: never)
    EXPECT_FALSE(ClearSligTask::DropPullNow(1505, true, 1552, 1576, lead));
    // (one that stands: on the door only)
    EXPECT_TRUE(ClearSligTask::DropPullNow(1564, false, 1552, 1576, 0));
    EXPECT_FALSE(ClearSligTask::DropPullNow(1520, false, 1552, 1576, 0));
}

// AO save_all: a lever whose self-closing trap door drops Sligs alive onto the floor it is pulled from is not pulled by him with them
// still about: they land and shoot (RuptureFarms return's path 12 from a save with no Slig to take over)
TEST(BotAoSaves, ALeverThatDropsSligsAliveOntoHisFloorIsPulledByHimOnlyWithThemDead)
{
    NavGraph g;
    g.Build(AoZulag3Door1(false, true));
    const World world = AoZulag3Door1World();
    const Domain d = Domain::Build(g, world, g.NodeAt(1314, 316, false), nullptr, false, true);
    s32 uses = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Use Lever#2003", 0) != 0)
        {
            continue;
        }
        uses++;
        EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(2006), 2}), a.mPre.end()) << a.mName;
        EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(2015), 2}), a.mPre.end()) << a.mName;
    }
    EXPECT_GT(uses, 0);
    // (deep under the door, they die in the fall: pulled at once)
    NavGraph h;
    h.Build(AoZulag3Door1(true, true));
    const World deep = AoZulag3Door1World(true);
    const Domain e = Domain::Build(h, deep, h.NodeAt(1314, 716, false), nullptr, false, true);
    for (const Goap::Action& a : e.mActions)
    {
        if (a.mName.rfind("Use Lever#2003", 0) == 0)
        {
            EXPECT_EQ(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(2006), 2}), a.mPre.end()) << a.mName;
        }
    }
}

TEST(BotAoSaves, AMudokonIsLedRoundASelfClosingTrapDoorWhereItHasAnotherWay)
{
    for (const bool ledgeEnd : {true, false})
    {
        NavGraph g;
        g.Build(AoZulag3Door1(false, ledgeEnd));
        World world;
        Entity mud = MakeEntity(EntityKind::eMudokon, 1003, 555, 192, 579, 216);
        world.mEntities.push_back(mud);
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 3001, 2628, 295, 2652, 319);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const Domain d = Domain::Build(g, world, g.NodeAt(590, 215, false), nullptr, false, true);
        bool rescue = false;
        bool needsOpen = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Rescue Mudokon#1003", 0) == 0)
            {
                rescue = true;
                needsOpen = needsOpen || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(123), 1}) != a.mPre.end();
            }
        }
        EXPECT_TRUE(rescue);
        // (with the ledge's end there to come down off, not through the door, which can't be held open for it)
        if (ledgeEnd)
        {
            EXPECT_FALSE(needsOpen);
        }
        bool timed = false;
        for (const NavEdge& e : g.Edges())
        {
            timed = timed || Domain::AoTimedTrapFall(g, e);
        }
        EXPECT_TRUE(timed);
    }
}

// (and where the door is its only way down to the portal: led onto the shut door, told to wait, and the lever pulled under
// it: "lead him to that same trap door. Tell him to wait then go right and drop down and flip the lever to drop him down")
TEST(BotAoSaves, AMudokonIsLedOntoASelfClosingTrapDoorAndDroppedWhereThatIsItsOnlyWay)
{
    // (no floor under the Mudokon's ledge, nothing past the door's ledge, and the portal on the floor under the door)
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(476, 215, 812, 215, 0));
    in.mLines.push_back(Line(1023, 316, 1885, 316, 0));
    in.mLines.push_back(Line(1025, 214, 1551, 214, 0));
    in.mLines.push_back(Line(1577, 214, 1880, 214, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 1552, 214, 1576, 238);
    trap.mSwitch = 123;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    World world = AoZulag3Door1World();
    world.mEntities.resize(1);
    Entity mud = MakeEntity(EntityKind::eMudokon, 1003, 555, 192, 579, 216);
    world.mEntities.push_back(mud);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 3001, 1602, 296, 1626, 320);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const Domain d = Domain::Build(g, world, g.NodeAt(590, 215, false), nullptr, false, true);
    bool lead = false;
    bool drop = false;
    std::string names;
    for (const Goap::Action& a : d.mActions)
    {
        names += a.mName + "\n";
        // (a cell past the door: it stops following on it, the cell behind him)
        lead = lead || a.mName == "Lead the Mudokons #1003 onto the trap doors of switch 123 at 1589,214 and leave them there";
        if (a.mName == "Drop the Mudokons #1003 through the trap doors of switch 123 with Lever#2003")
        {
            drop = true;
            // (the door shuts again by itself)
            for (const Goap::Fact& f : a.mEffects)
            {
                EXPECT_FALSE(f.mKey == Key::Switch(123));
            }
        }
    }
    EXPECT_TRUE(lead) << names;
    EXPECT_TRUE(drop);
    // (and the lead onto the door, a step on its own way, doesn't keep it "as it is" for something else)
    EXPECT_FALSE(Domain::WantedAsItIs(d.mStart, {Key::Mud(1003), 1}, d.mActions, false, nullptr, false));
    // (and left waiting there: saved from under the door, dropped through it first, with him at the floor under it)
    world.mEntities[1].mLive = true;
    world.mEntities[1].mLiveX = 1564;
    world.mEntities[1].mLiveY = 214;
    const Domain on = Domain::Build(g, world, g.NodeAt(1589, 214, false), nullptr, false, true);
    bool dropped = false;
    for (const Goap::Action& a : on.mActions)
    {
        if (a.mName.rfind("Rescue Mudokon#1003", 0) == 0 && a.mName.find(", dropped through its trap door first") != std::string::npos)
        {
            dropped = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(123), 1}) != a.mPre.end();
        }
    }
    EXPECT_TRUE(dropped);
    // (and the lever that drops it is pulled with it not saved yet: the door drops it onto a floor it lands on alive)
    bool pull = false;
    for (const Goap::Action& a : on.mActions)
    {
        if (a.mName.rfind("Use Lever#2003", 0) == 0)
        {
            pull = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(1003), 1}) == a.mPre.end();
        }
    }
    EXPECT_TRUE(pull);
    // (and falling through it: saved from where it lands)
    world.mEntities[1].mLiveY = 260;
    const Domain falling = Domain::Build(g, world, g.NodeAt(1314, 316, false), nullptr, false, true);
    bool rescue = false;
    for (const Goap::Action& a : falling.mActions)
    {
        rescue = rescue || a.mName.rfind("Rescue Mudokon#1003", 0) == 0;
    }
    EXPECT_TRUE(rescue);
}

// (AO: a Slig under a claw is shot when the claw's alarm lets nothing out: the Rupture Farms return's path 12, the claw of
// 1346,150 over the floor the trap door of 123 drops Sligs onto, its alarm of switch 0)
TEST(BotAoSaves, ASligUnderAClawIsShotWhenItsAlarmLetsNothingOut)
{
    World world;
    Entity claw = MakeEntity(EntityKind::eSecurityOrb, 2001, 1333, 119, 1366, 148);
    world.mEntities.push_back(claw);
    // (an orb read without its alarm's switch: kept clear of, as before)
    EXPECT_TRUE(::Bot::ClearSligTask::AlarmLetsOut(world, world.mEntities[0]));
    world.mEntities[0].mInputs[1] = 1;
    EXPECT_FALSE(::Bot::ClearSligTask::AlarmLetsOut(world, world.mEntities[0]));
    world.mEntities[0].mInputs[0] = 55;
    EXPECT_FALSE(::Bot::ClearSligTask::AlarmLetsOut(world, world.mEntities[0]));
    Entity spawner = MakeEntity(EntityKind::eSlig, 2002, 1500, 190, 1524, 214);
    spawner.mSwitch = 55;
    world.mEntities.push_back(spawner);
    EXPECT_TRUE(::Bot::ClearSligTask::AlarmLetsOut(world, world.mEntities[0]));
    // (and the Slig on its floor under it a target, or not)
    ::Bot::SligAt me;
    me.mX = 1314;
    me.mY = 315;
    ::Bot::SligAt other;
    other.mX = 1564;
    other.mY = 315;
    world.mSligs = {me, other};
    world.mSligs[0].mPossessed = true;
    s32 x = 0;
    const GameType was = GetGameType();
    SetGameType(GameType::eAo);
    EXPECT_FALSE(::Bot::ClearSligTask::Target(world, world.mSligs[0], nullptr, x));
    world.mEntities.pop_back();
    EXPECT_TRUE(::Bot::ClearSligTask::Target(world, world.mSligs[0], nullptr, x));
    EXPECT_EQ(x, 1564);
    SetGameType(was);
}

// The Scrabanian Temple's path 1, Secret Area A: the floor of 319 across cameras 7 and 8, the Slog kennels of switches 52 and 51
// at 634 and 291 either side of their zones of 428..625, Slig#7000 on the floor at 1500 and UXB#7005 between it and them at 1340:
// the walk into the zone between the kennels, and the UXB on its way to be turned off (the Domain plans the walk only once it is)
TEST(BotAoSaves, ASligIsWalkedIntoTheZoneBetweenTwoKennelsPastAUxbTurnedOffFirst)
{
    NavInput in;
    in.mIsAe = false;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(86, 319, 753, 319, 0));
    in.mLines.push_back(Line(1126, 319, 1793, 319, 0));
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
    World world;
    world.mSlogSpawners.push_back(std::array<s32, 4>{634, 319, 52, 10});
    world.mSlogSpawners.push_back(std::array<s32, 4>{291, 319, 51, 10});
    const s32 from = g.NodeAt(1514, 319, false);
    ASSERT_GE(from, 0);
    std::vector<s32> clears;
    std::vector<std::size_t> kennels;
    const s32 into = Domain::AoKennelZoneWalk(g, world, from, in.mFeatures[1], &clears, &kennels);
    ASSERT_GE(into, 0);
    EXPECT_GE(g.Nodes()[into].mX, 428);
    EXPECT_LE(g.Nodes()[into].mX, 625);
    // (no spawn points in the world: the middle of the zone, as before)
    EXPECT_LE(std::abs(g.Nodes()[into].mX - 462), 25);
    EXPECT_EQ(clears, std::vector<s32>{8005});
    EXPECT_EQ(kennels, (std::vector<std::size_t>{0, 1}));
    clears.clear();
    kennels.clear();
    // (a zone with no kennel of more than one Slog: none)
    world.mSlogSpawners[0][3] = 1;
    world.mSlogSpawners[1][3] = 1;
    EXPECT_LT(Domain::AoKennelZoneWalk(g, world, from, in.mFeatures[1], &clears, &kennels), 0);
}

// The same two kennels with their spawn points known (279 and 622, one facing each way): the Slig is walked to the mouth of the right one (615, 7 px in
// front of 622), facing the left; a zone that ends at 590 has no such cell and keeps the middle one, "not certain".
TEST(BotAoSaves, BetweenTwoKennelsTheSligStandsAtAKennelsMouth)
{
    const auto walk = [](s32 zoneEnd, bool* certain)
    {
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mSligsPullLevers = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(90, 319, 753, 319, 0));
        in.mLines.push_back(Line(1126, 319, 1793, 319, 0));
        for (const s32 sw : {52, 51})
        {
            NavFeature zone = Feature(FeatureKind::eSwitchZone, 428, 295, zoneEnd, 319);
            zone.mSwitch = sw;
            in.mFeatures.push_back(zone);
        }
        NavGraph g;
        g.Build(in);
        World world;
        world.mSlogSpawners.push_back(std::array<s32, 4>{634, 319, 52, 10});
        world.mSlogSpawners.push_back(std::array<s32, 4>{291, 319, 51, 10});
        world.mSlogSpawnAt.push_back({622, 1, 0});
        world.mSlogSpawnAt.push_back({279, 0, 0});
        const s32 from = g.NodeAt(1514, 319, false);
        std::vector<s32> clears;
        std::vector<std::size_t> kennels;
        const s32 into = Domain::AoKennelZoneWalk(g, world, from, in.mFeatures[0], &clears, &kennels, certain);
        return into < 0 ? -1 : g.Nodes()[static_cast<std::size_t>(into)].mX;
    };
    bool certain = false;
    const s32 x = walk(625, &certain);
    EXPECT_GE(x, 600);
    EXPECT_LE(x, 625);
    EXPECT_TRUE(certain);
    certain = true;
    const s32 shortZone = walk(590, &certain);
    EXPECT_GE(shortZone, 428);
    EXPECT_LE(shortZone, 590);
    EXPECT_FALSE(certain);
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

TEST(BotReflex, AWiredMudokonInTheNextCellWithNoEdgeToItIsNotGoneFor)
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

// AO, a ring Mudokon under a moving bomb: its code is begun only once the time the mine leaves him has been enough for all
// of it a few times running. Scrabania's path 9 on seed 2: 63 frames, 199 for one frame as the mine was seen to stop, then
// 66; begun on the 199, the mine had him six times over and the run was STUCK in path 7, aosa/br2.
TEST(BotMines, ARingMudokonsCodeIsNotBegunOnOneFramesTimeFromTheMine)
{
    const s32 need = 4 * 19 + 60;
    s32 run = 0;
    EXPECT_FALSE(RingMudTask::BeginsCode(run, 63, need));
    EXPECT_FALSE(RingMudTask::BeginsCode(run, 199, need));
    EXPECT_FALSE(RingMudTask::BeginsCode(run, 66, need));
    EXPECT_FALSE(RingMudTask::BeginsCode(run, 47, need));
    // (steady: begun on the third)
    EXPECT_FALSE(RingMudTask::BeginsCode(run, 250, need));
    EXPECT_FALSE(RingMudTask::BeginsCode(run, 249, need));
    EXPECT_TRUE(RingMudTask::BeginsCode(run, 248, need));
    EXPECT_TRUE(RingMudTask::BeginsCode(run, 247, need));
    // (one short: from the start again)
    EXPECT_FALSE(RingMudTask::BeginsCode(run, need, need));
    EXPECT_FALSE(RingMudTask::BeginsCode(run, 300, need));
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
    RingMudTask task(4009, at);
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
    // (and only once that time has held a few calls running: RingMudTask::BeginsCode)
    for (s32 i = 1; i < RingMudTask::kSteadyCalls; i++)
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
    for (s32 i = 1; i < RingMudTask::kSteadyCalls; i++)
    {
        EXPECT_EQ(word(task.Next(bot, "")), 0u);
        step();
        ASSERT_GT(clear(), need);
    }
    EXPECT_EQ(word(task.Next(bot, "")), 0x100u);
}

TEST(BotNav, AShadowLowerThanHeStandsHidesHimOnlyCrouchedInARunThatSavesThemInAo)
{
    {
        // 48 over the floor: stood he is 52 high, crouched 34
        NavGraph g;
        g.Build(LowShadowFloor(52, true));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0) << g.Text();
        ASSERT_GE(g.Nodes()[n].mX, 405) << g.Text();
        ASSERT_LE(g.Nodes()[n].mX, 445) << g.Text();
        EXPECT_FALSE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenStill);
        EXPECT_TRUE(g.Nodes()[n].mHiddenLow);
    }
    {
        // 55 over it: all of him stood
        NavGraph g;
        g.Build(LowShadowFloor(45, true));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
    {
        // not saving them: as it was, the 40
        NavGraph g;
        g.Build(LowShadowFloor(52, false));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
    {
        // AE, saving them: as it was
        NavInput in = LowShadowFloor(52, true);
        in.mIsAe = true;
        NavGraph g;
        g.Build(in);
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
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

TEST(BotAoSneak, ALegThatEndsOnTheLedgeOverASleepingSligInItsWakeDistanceIsSneaked)
{
    for (const s32 wake : {0, 150})
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mIsAe = false;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 215, 1639, 215, 0));
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        BotTestAccess::Set(bot, in, true, 1290, 215);
        SligAt slig;
        slig.mX = 1535;
        slig.mY = 318;
        slig.mAsleep = true;
        slig.mSeen = false;
        slig.mWake = wake;
        BotTestAccess::TheWorld(bot).mSligs.push_back(slig);
        const NavGraph& nav = bot.Nav();
        const s32 from = NodeNear(nav, 1290, 215);
        const s32 to = NodeNear(nav, 1434, 215);
        ASSERT_GE(from, 0) << nav.Text();
        ASSERT_GE(to, 0);
        ASSERT_NE(from, to);
        BotTestAccess::Put(bot, nav.Nodes()[from].mX, nav.Nodes()[from].mY);
        GoToTask task("to the ledge", [to](s32 n)
                      { return n == to; });
        s32 moves = 0;
        for (s32 i = 0; i < 6; i++)
        {
            const TaskStep step = task.Next(bot, "");
            if (step.mKind != TaskStep::Kind::ePrim)
            {
                break;
            }
            if (step.mPrim.mKind == Prim::Kind::eMoveTo)
            {
                moves++;
                EXPECT_EQ(step.mPrim.mGait, Gait::eSneak) << "wake " << wake << " to " << step.mPrim.mX;
            }
        }
        EXPECT_GT(moves, 0) << "wake " << wake;
    }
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
