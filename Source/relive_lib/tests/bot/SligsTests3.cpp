#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/ZWindow.hpp"
#include "../../Bot/ZCrossing.hpp"
#include "../../Bot/Facts/Throws.hpp"

// The Scrabanian Temple's path 1, Secret Area A: UXB#7005 at 1340 at the end of Slig#7000's beat of 1389..1539, with the shadow of
// 1364..1440 beside it (hidden cells 1389 and 1414). The slap from 1364 is done from the shadow at 1389 only in the frames the Slig's
// back is turned for the whole job: out, crouched, the slap, up and back (BeatWayTask::SlapPoses, Unshot).
static NavInput UxbBeatFloor()
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1264, 319, 1639, 319, 0));
    NavFeature zone = Feature(FeatureKind::eInvisibleZone, 1364, 200, 1440, 319);
    in.mFeatures.push_back(zone);
    return in;
}

static World KennelsAt279And622()
{
    World world;
    world.mSlogSpawners.push_back({279, 319, 51, 10});
    world.mSlogSpawners.push_back({622, 319, 52, 10});
    world.mSlogSpawnAt.push_back({279, 0, 0});
    world.mSlogSpawnAt.push_back({622, 1, 0});
    world.mSlogSpawnersSpent = {false, false};
    return world;
}

// ---- ZWindow (research/bgsligs_plan.md, W4): the frames it is certain a Slig of the background cannot look at a leg ----
static ZWindow::Slig ZSligOnABeat(s32 x, bool left, ZWindow::Phase phase)
{
    ZWindow::Slig s;
    s.mX = x;
    s.mFacingLeft = left;
    s.mPhase = phase;
    s.mLeftEnd = 7350;
    s.mRightEnd = 8514;
    s.mPauseLeft = 30;
    s.mPauseRight = 30;
    // (the least stand SEEN of it: here the data's 30 happened to be seen)
    s.mLeastStand = 30;
    return s;
}

static ZWindow::Leg ZLegOnTwoScreens()
{
    ZWindow::Leg leg;
    leg.mXa = 7500;
    leg.mXb = 7800;
    leg.mScreenLo = 7000;
    leg.mScreenHi = 8000;
    return leg;
}

// ---- ZCrossing: the one owner of the way over a screen with Sligs in the background (AO) ----
// AO's floor cells of a screen are 240..615 of its 1024 (every 25), and a cell of the next screen follows the last at once
struct ZScene final
{
    NavGraph mNav;
    s32 mFrame = 0;
    ZCrossing mCross;
    std::vector<s32> mPath;
    s32 mCur = -1;

    // Covers 265..365 and 415..515 on the first screen and 1290..1390 on the second; the floor ends at 640 or goes on to 1640
    explicit ZScene(bool twoScreens = false, s32 goalX = 440, s32 startX = 340)
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mZBodyScale = 100;
        in.mLines.push_back(Line(240, 200, twoScreens ? 1640 : 640, 200, 0));
        for (const std::pair<s32, s32>& c : std::vector<std::pair<s32, s32>>{{265, 365}, {415, 515}, {1290, 1390}})
        {
            NavFeature rock = Feature(FeatureKind::eZCover, c.first, 140, c.second, 202);
            rock.mAnyScale = true;
            in.mFeatures.push_back(rock);
        }
        mNav.Build(in);
        mGoal = mNav.NodeAt(goalX, 200, false);
        Place(startX);
    }
    void Place(s32 x)
    {
        mCur = mNav.NodeAt(x, 200, false);
        mAbe = AbeState();
        mAbe.mValid = true;
        mAbe.mX = mNav.Nodes()[mCur].mX;
        mAbe.mY = 200;
        mAbe.mMove = Move::eIdle;
        mAbe.mOnGround = true;
    }
    static SligAt Slig(s32 x, bool left)
    {
        SligAt s;
        s.mX = x;
        s.mY = 150;
        s.mFacingLeft = left;
        s.mHalf = true;
        s.mZShoot = true;
        s.mMotion = 2;
        s.mBeatMin = 240;
        s.mBeatMax = 615;
        s.mPauseLeft = 30;
        s.mPauseRight = 30;
        s.mPauseLeftMax = 59;
        s.mPauseRightMax = 59;
        s.mZShootDelay = 15;
        s.mZShots = 5;
        s.mId = 1;
        return s;
    }
    ZCrossing::Answer Ask(const std::vector<SligAt>& sligs)
    {
        mAbe.mFrame = static_cast<u32>(mFrame++);
        mNav.FindPath(mCur, mGoal, [](const NavEdge& e) { return e.mCost; }, mPath);
        EXPECT_FALSE(mPath.empty()) << "cur " << mCur << " goal " << mGoal << " nodes " << mNav.Nodes().size();
        return mCross.Ask(mNav, mAbe, sligs, mPath, mCur);
    }
    // The way from a cell to a goal cell (default the scene's)
    std::vector<s32> PathFrom(s32 x, s32 goalX = -1)
    {
        std::vector<s32> way;
        mNav.FindPath(mNav.NodeAt(x, 200, false), goalX < 0 ? mGoal : mNav.NodeAt(goalX, 200, false), [](const NavEdge& e) { return e.mCost; }, way);
        return way;
    }
    s32 mGoal = -1;
    AbeState mAbe;
};

// The answers in cover are the walk on to the last stop before the open (no window for that); then the leg over the open is timed
static ZCrossing::Answer ZLegOverTheOpen(ZScene& scene, const std::vector<SligAt>& sligs)
{
    ZCrossing::Answer a = scene.Ask(sligs);
    for (s32 i = 0; i < 4 && a.mKind == ZCrossing::Kind::eGo && (a.mSay.empty() || a.mSay.rfind("ZCrossing: on in cover", 0) == 0); i++)
    {
        scene.Place(scene.mNav.Nodes()[a.mStop].mX);
        a = scene.Ask(sligs);
    }
    return a;
}

// The leg over the open from the cover at 340 to the one at 440: 365, 390 and 415 are in the open (his box is 22 and 23 either side)
static s32 ZFirstGo(f64 x, bool left, s32 motion, s32 frames)
{
    ZScene scene;
    for (s32 f = 0; f < frames; f++)
    {
        SligAt s = ZScene::Slig(static_cast<s32>(x), left);
        s.mMotion = motion;
        const ZCrossing::Answer a = scene.Ask({s});
        if (a.mKind == ZCrossing::Kind::eGo)
        {
            return f;
        }
        EXPECT_EQ(a.mKind, ZCrossing::Kind::eHold);
        x += left ? -1.45 : 1.45;
    }
    return -1;
}

// ---- The ledge Slig of Scrabanian Temple 1 over cam 3: the numbers of research/bgsligs_plan.md 8d (his run from 6609 under it) ----
// AO's floor of cam 3 is the cells 6384..6759 of a line at 306, cam 4's from 7408 on a line at 309; the covers of the path's data.
struct ZLedge final
{
    NavGraph mNav;
    ZCrossing mCross;
    s32 mFrame = 0;
    std::vector<s32> mPath;
    s32 mCur = -1;
    s32 mGoal = -1;
    AbeState mAbe;

    ZLedge()
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mZBodyScale = 170;
        in.mLines.push_back(Line(6285, 306, 6912, 306, 0));
        in.mLines.push_back(Line(7292, 309, 7934, 309, 0));
        for (const std::array<s32, 4>& c : std::vector<std::array<s32, 4>>{{6522, 186, 6649, 349}, {6727, 220, 6854, 320}, {7371, 231, 7472, 316}})
        {
            NavFeature rock = Feature(FeatureKind::eZCover, c[0], c[1], c[2], c[3]);
            rock.mAnyScale = true;
            in.mFeatures.push_back(rock);
        }
        mNav.Build(in);
        mGoal = mNav.NodeAt(7608, 309, false);
        mCur = mNav.NodeAt(6609, 306, false);
        mAbe.mValid = true;
        mAbe.mX = 6609;
        mAbe.mY = 306;
        mAbe.mMove = Move::eIdle;
        mAbe.mOnGround = true;
    }
    // The ledge Slig (6701,176, beat 6685..6710, a delay of 8 and five shots) in a motion, facing a way
    static SligAt Ledge(bool left, s32 motion)
    {
        SligAt s;
        s.mX = 6701;
        s.mY = 176;
        s.mFacingLeft = left;
        s.mHalf = true;
        s.mZShoot = true;
        s.mMotion = motion;
        s.mBeatMin = 6685;
        s.mBeatMax = 6710;
        s.mPauseLeft = 30;
        s.mPauseRight = 30;
        s.mPauseLeftMax = 59;
        s.mPauseRightMax = 59;
        s.mZShootDelay = 8;
        s.mZShots = 5;
        s.mId = 2;
        return s;
    }
    ZCrossing::Answer Ask(const std::vector<SligAt>& sligs)
    {
        mAbe.mFrame = static_cast<u32>(mFrame++);
        mNav.FindPath(mCur, mGoal, [](const NavEdge& e) { return e.mCost; }, mPath);
        EXPECT_FALSE(mPath.empty());
        return mCross.Ask(mNav, mAbe, sligs, mPath, mCur);
    }
    // The Slig seen for these frames in a motion, the answers dropped (nothing is begun: the leg is not played)
    void See(bool left, s32 motion, s32 frames)
    {
        for (s32 f = 0; f < frames; f++)
        {
            Ask({Ledge(left, motion)});
            mCross.Reset();
        }
    }
    // It was seen to walk to its end, stand 30 frames, turn: the least stand seen is 30. Then it walks off, stands facing the way given for
    // the frames given
    void Lap(bool facingLeftNow, s32 stoodFor)
    {
        See(false, 2, 3);
        See(false, 0, 30);
        See(false, 5, 9);
        See(true, 2, 3);
        See(true, 0, 30);
        See(true, 5, 9);
        See(facingLeftNow, 2, 3);
        See(facingLeftNow, 0, stoodFor);
    }
};

// AO, paramonia_temple path 5: the web Paramites made runners onto the rocks of foot switch 9 (PlateAmbushTask, research/ao_pt5_plan.md's
// second plan, measured by hand in 16 starts). The cells come from the switch, its droppers and the screen's edge: the last cell of the
// webs' screen on the way out (4361: the cell on the webs' side of the one whose walk goes over the edge), the cell before the nearest
// rock's near edge for the run into the barrier's tunnel (3537), and the tunnel (3437).
static PlateAmbushRules::Cells PlateCells(NavGraph& g, std::vector<Entity>& rocks)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(3312, 1293, 4711, 1293, 0));
    g.Build(in);
    rocks.push_back(MakeEntity(EntityKind::eDropper, 6000, 3550, 1090, 3574, 1114));
    rocks.push_back(MakeEntity(EntityKind::eDropper, 6001, 3603, 1090, 3627, 1114));
    const s32 back = NodeNear(g, 3612, 1293);
    const s32 past = NodeNear(g, 4561, 1293);
    const s32 on = NodeNear(g, 3412, 1293);
    EXPECT_GE(back, 0);
    EXPECT_GE(past, 0);
    EXPECT_GE(on, 0);
    return PlateAmbushRules::CellsOf(g, rocks, back, past, on, 1);
}

// After a shot, no turn for the other kennel: the Slig stands facing the way it did, for as long as a Slog of either kennel is about or comes
TEST(BotSlig, AtAKennelsMouthItDoesNotTurnForTheOtherKennelAfterAShot)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 615, 319);
    World& w = BotTestAccess::TheWorld(bot);
    const World k = KennelsAt279And622();
    w.mSlogSpawners = k.mSlogSpawners;
    w.mSlogSpawnAt = k.mSlogSpawnAt;
    w.mSlogSpawnersSpent = k.mSlogSpawnersSpent;
    w.mSwitches[51] = 1;
    w.mSwitches[52] = 1;
    SligAt me;
    me.mX = 615;
    me.mY = 319;
    me.mPossessed = true;
    me.mFacingLeft = true;
    me.mMotion = 14;
    BotTestAccess::SetSligs(bot, {me});
    // the right kennel's Slog was shot; the left one's is seen on the screen's far side, running at it
    SlogAt slog;
    slog.mX = 340;
    slog.mY = 319;
    w.mSlogs.push_back(slog);
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->WalkInto(1, {0, 1});
    for (s32 i = 0; i < 20; i++)
    {
        BotTestAccess::Put(bot, 615, 319);
        const TaskStep step = task->Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
        EXPECT_EQ(step.mPrim.mBits & (static_cast<u32>(Btn::eLeft) | static_cast<u32>(Btn::eRight)), 0u) << i;
    }
}

// Walked into the kennels' zone and stood on its last cell, the kennels' switch not on yet and no Slog seen: held there, not the burst's chant that
// gives the Slig up. The Scrabanian Temple's path 1: stepped onto 615, it chanted at once and was out of the Slig before the first Slog came.
TEST(BotSlig, StoodInTheZoneBeforeTheKennelsAreGoingItIsHeldNotGivenUp)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 615, 319);
    World& w = BotTestAccess::TheWorld(bot);
    const World k = KennelsAt279And622();
    w.mSlogSpawners = k.mSlogSpawners;
    w.mSlogSpawnAt = k.mSlogSpawnAt;
    w.mSlogSpawnersSpent = k.mSlogSpawnersSpent;
    SligAt me;
    me.mX = 615;
    me.mY = 319;
    me.mPossessed = true;
    me.mFacingLeft = true;
    BotTestAccess::SetSligs(bot, {me});
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->WalkInto(0, {0, 1});
    for (s32 i = 0; i < 12; i++)
    {
        BotTestAccess::Put(bot, 615, 319);
        const TaskStep step = task->Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim) << i;
        EXPECT_EQ(step.mPrim.mBits & static_cast<u32>(Btn::eChant), 0u) << i;
    }
}

// A Slig walked into the kennels' zone over a screen's edge goes the last cells before the edge a step at a time (a press of one frame while it stands):
// stepped over, it lands on the edge cell of the next screen; walked on and let go of after it, it ends 50 px further in, on the worst cell. From
// far off the screen's edge: a walk, as before.
TEST(BotSlig, WalkedIntoTheZoneOverAScreensEdgeTheLastCellsAreSteps)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 319, 615, 319, 0));
    in.mLines.push_back(Line(1264, 319, 1639, 319, 0));
    const auto first = [&](s32 x)
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 1589, 213);
        World& w = BotTestAccess::TheWorld(bot);
        const World k = KennelsAt279And622();
        w.mSlogSpawners = k.mSlogSpawners;
        w.mSlogSpawnAt = k.mSlogSpawnAt;
        w.mSlogSpawnersSpent = k.mSlogSpawnersSpent;
        SligAt me;
        me.mX = x;
        me.mY = 319;
        me.mPossessed = true;
        me.mFacingLeft = true;
        BotTestAccess::SetSligs(bot, {me});
        const s32 cell = bot.Nav().NodeAt(615, 319, false);
        std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
        task->WalkInto(cell + 1, {0, 1});
        TaskStep step;
        for (s32 i = 0; i < 4; i++)
        {
            step = task->Next(bot, "");
        }
        return step;
    };
    const TaskStep near = first(1339);
    ASSERT_EQ(near.mKind, TaskStep::Kind::ePrim);
    EXPECT_EQ(near.mPrim.mFrames, 1);
    const TaskStep far = first(1639);
    ASSERT_EQ(far.mKind, TaskStep::Kind::ePrim);
    EXPECT_GT(far.mPrim.mFrames, 1);
}

TEST(BotZWindow, FramesCertainByWhatIsSeen)
{
    const ZWindow::Params p = ZWindow::ParamsFor();
    const ZWindow::Leg leg = ZLegOnTwoScreens();
    // On the screen, facing a place of the leg: 0, walking or standing
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7600, false, ZWindow::Phase::eWalk), leg, p), 0);
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7600, true, ZWindow::Phase::eStand), leg, p), 0);
    // Walking away, 100 px from its end: 100 / 1.5 (67 frames), the least stand seen 30, the turn 9
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7450, true, ZWindow::Phase::eWalk), leg, p), 67 + 30 + 9);
    // Standing at its end, back to the leg, seen standing 12 frames: 18 more, and the turn
    ZWindow::Slig stood = ZSligOnABeat(7350, true, ZWindow::Phase::eStand);
    stood.mStoodFor = 12;
    EXPECT_EQ(ZWindow::FramesCertain(stood, leg, p), 18 + 9);
    // The data's pause is not used: with no stand seen yet the least is 0, with the least seen (AO m3.trace 15; AE's Barracks 10, pause
    // 30 fixed, 11..13 and 21..22) that
    ZWindow::Slig unseen = ZSligOnABeat(7450, true, ZWindow::Phase::eWalk);
    unseen.mLeastStand = 0;
    EXPECT_EQ(ZWindow::FramesCertain(unseen, leg, p), 67 + 9);
    unseen.mLeastStand = 15;
    EXPECT_EQ(ZWindow::FramesCertain(unseen, leg, p), 67 + 15 + 9);
    unseen.mLeastStand = 11;
    unseen.mPauseLeft = 30;
    unseen.mPauseRight = 30;
    EXPECT_EQ(ZWindow::FramesCertain(unseen, leg, p), 67 + 11 + 9);
    // (AE: the timer it is read from)
    stood.mPauseLeftNow = 7;
    EXPECT_EQ(ZWindow::FramesCertain(stood, leg, p), 7 + 9);
    // On the next screen, 150 px from the edge, walking towards this one: 100 frames
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(6850, false, ZWindow::Phase::eWalk), leg, p), 100);
    // Turning, or in its shoot motion, on the screen: 0
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7450, true, ZWindow::Phase::eTurn), leg, p), 0);
    EXPECT_EQ(ZWindow::FramesCertain(ZSligOnABeat(7450, true, ZWindow::Phase::eShoot), leg, p), 0);
    // No beat known: nothing is certain
    ZWindow::Slig none = ZSligOnABeat(7450, true, ZWindow::Phase::eWalk);
    none.mLeftEnd = 0;
    none.mRightEnd = 0;
    EXPECT_EQ(ZWindow::FramesCertain(none, leg, p), 0);
    // The most speed it has: faster, sooner
    ZWindow::Params fast = p;
    fast.mSpeed100 = 300;
    EXPECT_LT(ZWindow::FramesCertain(ZSligOnABeat(7450, true, ZWindow::Phase::eWalk), leg, fast), 67 + 30 + 9);
}

TEST(BotZWindow, VoidAfterAShotOrAWord)
{
    const ZWindow::Params p = ZWindow::ParamsFor();
    const ZWindow::Slig word = ZSligOnABeat(6850, false, ZWindow::Phase::eOther);
    EXPECT_TRUE(ZWindow::Void(word));
    EXPECT_EQ(ZWindow::FramesCertain(word, ZLegOnTwoScreens(), p), 0);
    // The game's motions as phases: AO 43 and AE 42 are the shoot motion, 22 (AO) a word
    EXPECT_EQ(ZWindow::PhaseOf(false, 43, false), ZWindow::Phase::eShoot);
    EXPECT_EQ(ZWindow::PhaseOf(true, 42, false), ZWindow::Phase::eShoot);
    EXPECT_EQ(ZWindow::PhaseOf(false, 22, true), ZWindow::Phase::eOther);
    EXPECT_EQ(ZWindow::PhaseOf(false, 5, true), ZWindow::Phase::eTurn);
    EXPECT_EQ(ZWindow::PhaseOf(false, 0, true), ZWindow::Phase::eStand);
    EXPECT_EQ(ZWindow::PhaseOf(false, 0, false), ZWindow::Phase::eWalk);
}

TEST(BotZWindow, TheLegFitsWhenEverySligIsLateEnough)
{
    const ZWindow::Params p = ZWindow::ParamsFor();
    const ZWindow::Leg leg = ZLegOnTwoScreens();
    std::vector<ZWindow::Slig> sligs = {ZSligOnABeat(7450, true, ZWindow::Phase::eWalk), ZSligOnABeat(6850, false, ZWindow::Phase::eWalk)};
    // The least is the second's 100
    EXPECT_EQ(ZWindow::FramesCertain(sligs, leg, p), 100);
    EXPECT_TRUE(ZWindow::Fits(sligs, leg, p, 90));
    EXPECT_FALSE(ZWindow::Fits(sligs, leg, p, 91));
    // One that looks now: no leg fits
    sligs.push_back(ZSligOnABeat(7600, false, ZWindow::Phase::eWalk));
    EXPECT_FALSE(ZWindow::Fits(sligs, leg, p, 1));
    // None: any leg
    EXPECT_TRUE(ZWindow::Fits({}, leg, p, 5000));
}

TEST(BotZWindow, TheMarginBetweenScreensCostsASligNoFrames)
{
    ZWindow::Params p = ZWindow::ParamsFor();
    ZWindow::Leg leg;
    leg.mXa = 8471;
    leg.mXb = 8709;
    leg.mScreenLo = 8437;
    leg.mScreenHi = 8770;
    ZWindow::Slig s = ZSligOnABeat(7778, false, ZWindow::Phase::eWalk);
    // As one floor: 659 px at 1.5 is some 440 frames
    EXPECT_GT(ZWindow::FramesCertain(s, leg, p), 400);
    // With the margin of 7808..8437 a Slig put on the next screen in the frame it walks off this one: 30 px, 20 frames, and on
    p.mGaps.push_back({7808, 8437});
    const s32 frames = ZWindow::FramesCertain(s, leg, p);
    EXPECT_GE(frames, 18);
    EXPECT_LE(frames, 24);
}

TEST(BotZCross, HoldsUntilEveryPieceFitsAndGoesOnTheFirstFrameItDoes)
{
    // A Slig walking left towards the beat's end at 240, facing the leg's side: it looks at the leg until it is past it (x < 340), then
    // has 100 px to its end, the stand and the turn. The leg is a run of 30 frames: the first frame it cannot be back before is a go
    const s32 go = ZFirstGo(520, true, 2, 400);
    ASSERT_GT(go, 0);
    // (it is by then behind the leg)
    EXPECT_LT(520 - 1.45 * go, 345);
    // One that is near its end, behind the leg, is held for: it turns and looks again within the leg's time
    // (a delay of 1: its first bullet comes 7 frames after the sight, inside the leg's open stretch of some 20)
    SligAt atItsEnd = ZScene::Slig(240, true);
    atItsEnd.mMotion = 0;
    atItsEnd.mZShootDelay = 1;
    ZScene near;
    EXPECT_EQ(near.Ask({atItsEnd}).mKind, ZCrossing::Kind::eHold);
    ZScene far;
    SligAt farOff = ZScene::Slig(335, true);
    farOff.mZShootDelay = 1;
    EXPECT_EQ(far.Ask({farOff}).mKind, ZCrossing::Kind::eGo);
}

// A leg none of the Slig's beats leaves a window for is not failed: after one round of them it is the older tactic's (SligCycle's watching from cover), which has an answer
// (Scrabania's path 6, the leg 3662 -> 3562 into the well past the Slig of 3455..3639: held 4837 frames, failed, and back and forth between paths 4 and 6 for 33,000 frames).
TEST(BotZCross, NeverGoesAtBestAndHandsTheLegToTheOlderTacticAfterOneRound)
{
    ZScene scene;
    s32 holds = 0;
    ZCrossing::Kind last = ZCrossing::Kind::eHold;
    for (s32 f = 0; f < 3000; f++)
    {
        // A Slig that stands facing the leg for ever
        SligAt s = ZScene::Slig(450, true);
        s.mMotion = 0;
        const ZCrossing::Answer a = scene.Ask({s});
        last = a.mKind;
        ASSERT_NE(a.mKind, ZCrossing::Kind::eGo);
        ASSERT_NE(a.mKind, ZCrossing::Kind::eFail);
        if (a.mKind == ZCrossing::Kind::eNone)
        {
            break;
        }
        holds++;
    }
    EXPECT_EQ(last, ZCrossing::Kind::eNone);
    EXPECT_GE(holds, 300);
    EXPECT_LE(holds, 1100);
    // (and it stays the older tactic's while he stands there)
    SligAt s = ZScene::Slig(450, true);
    s.mMotion = 0;
    EXPECT_EQ(scene.Ask({s}).mKind, ZCrossing::Kind::eNone);
    EXPECT_EQ(scene.Ask({s}).mKind, ZCrossing::Kind::eNone);
}

TEST(BotZCross, ALegBegunIsFinishedWhateverTheSligsDoNext)
{
    ZScene scene;
    ZCrossing::Answer a = scene.Ask({ZScene::Slig(335, true)});
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eGo);
    const s32 stop = a.mStop;
    EXPECT_EQ(scene.mNav.Nodes()[stop].mX, 440);
    // One cell into the open, a Slig faces him: no stop, no turning back, the leg is on
    scene.Place(390);
    a = scene.Ask({ZScene::Slig(450, true)});
    EXPECT_EQ(a.mKind, ZCrossing::Kind::eGo);
    EXPECT_EQ(a.mStop, stop);
    // At the stop, 14 px short of its cell, the box out of the cover: still the leg's (the way goes on from it)
    scene.mGoal = scene.mNav.NodeAt(590, 200, false);
    scene.Place(440);
    scene.mAbe.mX = 426;
    a = scene.Ask({ZScene::Slig(450, true)});
    EXPECT_EQ(a.mKind, ZCrossing::Kind::eGo);
    // On its cell and at rest: the leg is over
    scene.mAbe.mX = 440;
    a = scene.Ask({ZScene::Slig(450, true)});
    EXPECT_TRUE(a.mSay.find("at rest at 440") != std::string::npos) << a.mSay;
    EXPECT_NE(a.mStop, stop);
}

// A step over the gap between two screens: AO puts whoever walks into the margin onto the next screen in the same frame
TEST(BotZCross, AStepOverTheGapBetweenScreensCostsOneCellNotItsPixels)
{
    // The measured leg: 4711 to 5360 is 649 px, and took one cell's time (4717 at +12, 5403 at +18). By its pixels it was 236 frames
    const std::vector<std::pair<s32, s32>> gaps = {{4711, 5360}};
    NavNode a;
    a.mX = 4711;
    NavNode b;
    b.mX = 5360;
    NavEdge walk;
    walk.mKind = EdgeKind::eWalk;
    EXPECT_EQ(ZCrossing::WalkedPx(4711, 5360, gaps), static_cast<s32>(ZCrossing::kCell));
    EXPECT_EQ(ZCrossing::WalkedPx(5360, 4711, gaps), static_cast<s32>(ZCrossing::kCell));
    EXPECT_LE(ZCrossing::EdgeFrames(walk, a, b, gaps), 15);
    EXPECT_GE(ZCrossing::EdgeFrames(walk, a, b, gaps), 9);
    // Without the gap it is the pixels
    EXPECT_GT(ZCrossing::EdgeFrames(walk, a, b, {}), 200);
    // The leg over two screens: from the cover at 490 over the open of both to the cover at 1330, 75 frames, not 300
    ZScene scene(true, 1330, 490);
    ZCrossing::Plan plan;
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, scene.PathFrom(490), scene.PathFrom(490).size() - 1, Gait::eWalk, ZCrossing::Gaps(scene.mNav), 0, plan));
    EXPECT_LE(plan.mFrames, 100);
    EXPECT_GE(plan.mFrames, 60);
    // Two pieces, one on each screen
    ASSERT_EQ(plan.mPieces.size(), 2u);
    EXPECT_EQ(plan.mPieces[0].mScreenLo, 0);
    EXPECT_EQ(plan.mPieces[1].mScreenLo, 1024);
    EXPECT_LT(plan.mPieces[0].mT1, plan.mPieces[1].mT1);
}

TEST(BotZCross, ASligMattersToAPieceOnlyOnItsOwnScreen)
{
    // The leg from 490 to 1330: a piece on each screen. One that looks at the second screen only (standing on it facing the leg) holds
    // the leg; the same one on the first screen's side of the leg's frames does not matter to the first screen's piece
    ZScene both(true, 1330, 490);
    SligAt onSecond = ZScene::Slig(1500, true);
    onSecond.mBeatMin = 1280;
    onSecond.mBeatMax = 1639;
    onSecond.mMotion = 0;
    onSecond.mZShootDelay = 1;
    const ZCrossing::Answer onSecondAnswer = ZLegOverTheOpen(both, {onSecond});
    EXPECT_EQ(onSecondAnswer.mKind, ZCrossing::Kind::eHold) << onSecondAnswer.mSay;
    // On the second screen, facing right at its far end, away from the leg: it turns after 6 + 9 frames and looks at the second piece,
    // which is over (he is in the cover of the second screen) before the burst's first bullet, 21 frames after the sight
    ZScene away(true, 1330, 490);
    SligAt gone = ZScene::Slig(1630, false);
    gone.mBeatMin = 1280;
    gone.mBeatMax = 1639;
    const ZCrossing::Answer goneAnswer = ZLegOverTheOpen(away, {gone});
    EXPECT_EQ(goneAnswer.mKind, ZCrossing::Kind::eGo) << goneAnswer.mSay;
}

TEST(BotZWindow, ASligCanBeLateByItsPausesAndItsSpeed)
{
    const ZWindow::Params p = ZWindow::ParamsFor();
    // Standing at its left end 7350, back to the leg (facing left), seen to begin its stand, the least stand seen of it 10: at its fastest
    // it turns at 10 + 9 and looks at the leg at 19. A piece that begins at 25 is one it may be looking at: it can be 29 late
    ZWindow::Slig s = ZSligOnABeat(7350, true, ZWindow::Phase::eStand);
    s.mLeastStand = 10;
    s.mStoodFor = 0;
    s.mPauseLeftMax = 59;
    s.mPauseRightMax = 59;
    ZWindow::Piece piece;
    piece.mXa = 7500;
    piece.mXb = 7800;
    piece.mScreenLo = 7000;
    piece.mScreenHi = 8000;
    piece.mT0 = 0;
    piece.mT1 = 8;
    // (the leg is over, with the margin, before the earliest it can look: 19 frames)
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    piece.mT0 = 25;
    piece.mT1 = 40;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    // With the pause read (AE's timer, 20 left) nothing is late: it looks from 29 to 32
    s.mPauseLeftNow = 20;
    piece.mT0 = 0;
    piece.mT1 = 15;
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    piece.mT1 = 40;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    // A pause that is fixed (most = least): the same, and still not within the margin of 19
    s.mPauseLeftNow = -1;
    s.mPauseLeftMax = 30;
    piece.mT0 = 0;
    piece.mT1 = 8;
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 0, 1));
    // A piece wholly after it has walked off on its screen's far side: 100 px of walk is more than the piece's time. Not a window of
    // its own: nothing is asked of a piece the Slig is not on the screen of
    // One that has walked off by the time the piece begins at its fastest, facing away: on its screen's first cells facing right,
    // looking at his x of 1292 for 14 frames, a piece from frame 48 is not one it looks at; nor with the 4 % and 2 and a pause
    ZWindow::Piece late = piece;
    late.mXa = 1254;
    late.mXb = 1331;
    late.mScreenLo = 1024;
    late.mScreenHi = 2047;
    late.mT0 = 48;
    late.mT1 = 85;
    ZWindow::Slig passing = ZSligOnABeat(1270, false, ZWindow::Phase::eWalk);
    passing.mLeftEnd = 1280;
    passing.mRightEnd = 1639;
    EXPECT_FALSE(ZWindow::MayHit(passing, {late}, p, 0, 1));
    late.mT0 = 5;
    EXPECT_TRUE(ZWindow::MayHit(passing, {late}, p, 0, 1));
    ZWindow::Slig other = ZSligOnABeat(1500, false, ZWindow::Phase::eWalk);
    other.mLeftEnd = 1280;
    other.mRightEnd = 1639;
    EXPECT_FALSE(ZWindow::MayHit(other, {piece}, p, 0, 1));
}

TEST(BotZWindow, ABurstFindsHimOnlyIfHeIsInTheOpenAtOneOfItsBullets)
{
    const ZWindow::Params p = ZWindow::ParamsFor();
    // A Slig at 7600 walking right on a beat 7350..7850, looking at the leg now: it sees him at once, the bullets come at 15 + 6 + 2k
    ZWindow::Slig s = ZSligOnABeat(7600, false, ZWindow::Phase::eWalk);
    ZWindow::Piece piece;
    piece.mXa = 7650;
    piece.mXb = 7750;
    piece.mScreenLo = 7000;
    piece.mScreenHi = 8000;
    piece.mT0 = 0;
    piece.mT1 = 20;
    // In the open for 20 frames: the first bullet is at 21, after he is covered
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 15, 5));
    // 22 frames: at 21 he is out still
    piece.mT1 = 22;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece}, p, 15, 5));
    // The same Slig with a delay of 8 (the ledge Slig's): the first bullet at 14
    piece.mT1 = 16;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece}, p, 8, 5));
    EXPECT_FALSE(ZWindow::MayHit(s, {piece}, p, 15, 5));
    // A sight is in the open and the bullets come after he is covered and out again: the second piece, on another screen, is not shot at
    ZWindow::Piece other = piece;
    other.mScreenLo = 8000;
    other.mScreenHi = 9000;
    other.mT0 = 30;
    other.mT1 = 50;
    piece.mT1 = 10;
    EXPECT_FALSE(ZWindow::MayHit(s, {piece, other}, p, 15, 5));
    // ... on its own screen again while the burst runs: shot at
    other.mScreenLo = 7000;
    other.mScreenHi = 8000;
    EXPECT_TRUE(ZWindow::MayHit(s, {piece, other}, p, 15, 5));
    // A Slig whose state is not known looks at him wherever he is in the open; one in its shoot motion has its bullets still to come
    ZWindow::Slig word = ZSligOnABeat(7600, false, ZWindow::Phase::eOther);
    EXPECT_TRUE(ZWindow::MayHit(word, {piece}, p, 15, 5));
    ZWindow::Slig shoot = ZSligOnABeat(7600, false, ZWindow::Phase::eShoot);
    EXPECT_TRUE(ZWindow::MayHit(shoot, {piece}, p, 15, 5));
}

TEST(BotZCross, TheStandingBoxIsNotScaledTwice)
{
    // AO's body scale is 1.7 of the half-size box: NavGraph::ZCovered scales what it is given. His standing box is 22 and 23 in game px:
    // a cover 6727..6854 has his whole box at 6759 (6737..6782) and not at 6745 (6723)
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mZBodyScale = 170;
    in.mLines.push_back(Line(6400, 306, 7000, 306, 0));
    NavFeature cover = Feature(FeatureKind::eZCover, 6727, 220, 6854, 320);
    cover.mAnyScale = true;
    in.mFeatures.push_back(cover);
    NavGraph nav;
    nav.Build(in);
    EXPECT_TRUE(ZCrossing::StandingCovered(nav, 6759, 306));
    EXPECT_TRUE(ZCrossing::StandingCovered(nav, 6749, 306));
    EXPECT_FALSE(ZCrossing::StandingCovered(nav, 6745, 306));
    EXPECT_TRUE(ZCrossing::StandingCovered(nav, 6831, 306));
    EXPECT_FALSE(ZCrossing::StandingCovered(nav, 6834, 306));
}

TEST(BotZCross, TheFastestGaitFirstAtRestOnTheCellAndTheWalkWhereARunHasNoRoom)
{
    // 340 to 440 is 100 px: the pilot walks a leg under 125 px (Kinematics::RunFromPx), so a walk, gone straight to the cell
    ZScene scene;
    ZCrossing::Answer a = scene.Ask({ZScene::Slig(335, true)});
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eGo);
    EXPECT_TRUE(a.mDirect);
    EXPECT_EQ(a.mGait, Gait::eWalk);
    EXPECT_EQ(scene.mNav.Nodes()[a.mStop].mX, 440);
    // Two cells (50) is no room for a run's stop: the plan has no run, and a walk
    const std::vector<s32> two = scene.PathFrom(340, 390);
    ZCrossing::Plan plan;
    EXPECT_FALSE(ZCrossing::PlanLeg(scene.mNav, two, two.size() - 1, Gait::eRun, {}, 0, plan));
    EXPECT_TRUE(ZCrossing::PlanLeg(scene.mNav, two, two.size() - 1, Gait::eWalk, {}, 0, plan));
    // The run's frames: 3, 6.24 px a frame to 56 short, and the stop's walk (20): well under the walk's
    const std::vector<s32> leg = scene.PathFrom(340, 440);
    ZCrossing::Plan run;
    ZCrossing::Plan walk;
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, leg, leg.size() - 1, Gait::eRun, {}, 0, run));
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, leg, leg.size() - 1, Gait::eWalk, {}, 0, walk));
    EXPECT_LT(run.mFrames, walk.mFrames);
    EXPECT_TRUE(run.mDirect);
}

TEST(BotZCross, TheWalkWhereTheRunIsSeenAndNeitherPasses)
{
    // A Slig that looks at the leg for all of a run's frames and a walk's alike: neither, never "at best"
    ZScene scene;
    SligAt looks = ZScene::Slig(450, true);
    looks.mMotion = 0;
    EXPECT_EQ(scene.Ask({looks}).mKind, ZCrossing::Kind::eHold);
}

TEST(BotZCross, WorkInTheOpenIsPartOfTheLegAndTheWayBack)
{
    // The goal in the open (390, between the covers), a task that works there for 72 frames: the leg is the way out, the work and the way
    // back as one piece, longer than the way out alone
    ZScene scene(false, 390, 340);
    const std::vector<s32> out = scene.PathFrom(340, 390);
    ZCrossing::Plan plain;
    ZCrossing::Plan worked;
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, out, out.size() - 1, Gait::eWalk, {}, 0, plain));
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, out, out.size() - 1, Gait::eWalk, {}, 72, worked));
    ASSERT_EQ(plain.mPieces.size(), 1u);
    ASSERT_EQ(worked.mPieces.size(), 1u);
    EXPECT_GE(worked.mPieces[0].mT1 - plain.mPieces[0].mT1, 72);
    // A Slig that looks at it in the 100th frame, after the way out and the work (some 30 + 72): held for with the work, not without it
    EXPECT_EQ(plain.mPieces[0].mScreenLo, worked.mPieces[0].mScreenLo);
}

TEST(BotZCross, ASligNotYetMadeCountsOnlyToPiecesOnItsScreens)
{
    // A Slig of the map that is not in the world yet (its screen has not been shown): nothing of it is known, so a piece on a screen its
    // beat reaches is not passed on a guess; one on a screen it cannot reach is not its business
    ZScene scene(true, 1330, 490);
    SligAt later = ZScene::Slig(1630, false);
    later.mBeatMin = 1280;
    later.mBeatMax = 1639;
    later.mSeen = false;
    const ZCrossing::Answer laterAnswer = ZLegOverTheOpen(scene, {later});
    // (it starts as the map has it, facing right, away from the leg: nothing to wait for, and it is never held for)
    EXPECT_NE(laterAnswer.mKind, ZCrossing::Kind::eHold) << laterAnswer.mSay;
    ZScene first;
    SligAt farAway = ZScene::Slig(1630, false);
    farAway.mBeatMin = 1280;
    farAway.mBeatMax = 1639;
    farAway.mSeen = false;
    EXPECT_NE(first.Ask({farAway}).mKind, ZCrossing::Kind::eHold);
}

TEST(BotZCross, AScreenOfNoSligIsAStopAndOneTheyWalkIsNot)
{
    // From the cover at 440 on the first screen to the cover at 1340 on the second. A Slig stood facing the leg on the first screen
    SligAt first = ZScene::Slig(300, false);
    first.mMotion = 0;
    // Beats over both screens: the cells of the second are open too, the leg goes on to the cover of the second
    ZScene both(true, 1340, 440);
    SligAt wide = first;
    wide.mBeatMax = 1639;
    ZCrossing::Answer a = ZLegOverTheOpen(both, {wide});
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eHold) << a.mSay;
    EXPECT_NE(a.mSay.find("->1314"), std::string::npos) << a.mSay;
    // A beat that stays on the first screen: the second is no one's, its cells are stops, and the leg ends on the first of them
    ZScene one(true, 1340, 440);
    s32 firstCell = 1 << 28;
    for (const NavNode& n : one.mNav.Nodes())
    {
        if (n.mX >= 1024)
        {
            firstCell = std::min(firstCell, n.mX);
        }
    }
    a = ZLegOverTheOpen(one, {first});
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eHold);
    EXPECT_NE(a.mSay.find("->" + std::to_string(firstCell)), std::string::npos) << a.mSay;
}

// A cover cell whose standing box overlaps the box of a z-shooter at the place it turns is no stop: standing there he pins it (its turn is undone while
// the boxes overlap, Slig.cpp Brain_Turning), so no go from there is certain. Scrabanian Temple 3: 1514 under the Slig that turns at 1490, 1539 is the stop.
TEST(BotZCross, ACoverCellOverlappingASligAtItsTurnIsNoStop)
{
    // The same Slig walking left towards the leg, its beat 240..615: from the cover cell 340 the leg is held for
    SligAt walking = ZScene::Slig(520, true);
    ZScene free;
    EXPECT_EQ(free.Ask({walking}).mKind, ZCrossing::Kind::eHold);
    // Its beat 300..615 turns at 314, where the standing box at 340 (318..363) meets it: 340 is no stop, and the way out of it is gone at once
    SligAt pinned = walking;
    pinned.mBeatMin = 300;
    ZScene scene;
    const ZCrossing::Answer a = scene.Ask({pinned});
    EXPECT_EQ(a.mKind, ZCrossing::Kind::eGo) << a.mSay;
    EXPECT_NE(a.mSay.find("out of the open at 340"), std::string::npos) << a.mSay;
}

// Rule 16 (research/bgsligs_plan.md 9c): a burst pending from his last sight in the open counts in every go until it is over (its delay + 6 + 2 per shot).
// Scrabanian Temple 3's well: stood in the open at 615 as #4006 turned, the leg 515 -> 415 "no burst can find him" counted sights from its own start, and
// the last bullet of the old sight hit him on it.
TEST(BotZCross, AGoWaitsForTheBurstOfHisLastSightInTheOpen)
{
    SligAt far = ZScene::Slig(335, true);
    far.mZShootDelay = 1;
    far.mZShots = 3;
    // (from the cover at 340: the leg 340 -> 440 goes at once)
    ZScene fresh;
    fresh.Place(340);
    EXPECT_EQ(fresh.Ask({far}).mKind, ZCrossing::Kind::eGo);
    ZScene scene;
    // (in the open at 390, between the covers: the Ask notes where he stands)
    scene.Place(390);
    scene.Ask({far});
    // (the leg that answer began is over: he is back in the cover)
    scene.mCross.Reset();
    scene.Place(340);
    // (the burst of that sight: 1 + 6 + 2 * 3 frames and a margin: held within, gone after)
    EXPECT_EQ(scene.Ask({far}).mKind, ZCrossing::Kind::eHold);
    s32 holds = 0;
    ZCrossing::Kind last = ZCrossing::Kind::eHold;
    for (s32 f = 0; f < 60 && last == ZCrossing::Kind::eHold; f++)
    {
        last = scene.Ask({far}).mKind;
        holds += last == ZCrossing::Kind::eHold ? 1 : 0;
    }
    EXPECT_EQ(last, ZCrossing::Kind::eGo);
    EXPECT_LT(holds, 30);
}

// A Slig of the map not made yet (its screen is not loaded): it is made as the screen loads and cannot have looked before, so a leg that is open on its
// screen for fewer frames than its wait to shoot passes, a longer one is held for (Scrabanian Temple 3's #4006, delay 60, whose screen is entered by a
// run of 20 open frames)
TEST(BotZCross, ASligNotMadeYetIsSimulatedFromItsMapStateAndNeverHeldFor)
{
    // A Slig of the map not made yet, facing the leg: its sight at the first frame of the leg on its screen, its bullets at sight + delay + 6 + 2 per shot.
    // A leg open there for fewer frames than that goes; one it can shoot is failed at once (nothing he waits for changes it), never held.
    SligAt later = ZScene::Slig(1630, true);
    later.mBeatMin = 1280;
    later.mBeatMax = 1639;
    later.mSeen = false;
    later.mZShootDelay = 400;
    later.mZShots = 5;
    ZScene scene(true, 1330, 490);
    EXPECT_NE(ZLegOverTheOpen(scene, {later}).mKind, ZCrossing::Kind::eHold);
    later.mZShootDelay = 8;
    ZScene again(true, 1330, 490);
    const ZCrossing::Answer a = ZLegOverTheOpen(again, {later});
    EXPECT_NE(a.mKind, ZCrossing::Kind::eHold) << a.mSay;
}

// A Slig not made yet is made standing at its end of the beat, facing away from him: out its first pause and the least stand of that end (its TLV's), then the turn,
// its look and its delay, before a bullet. Paramonia 2's leg 2663 -> 3437 past the Slig of 3595 (bounds 3570/3595, delay 30) is walked in every full game.
TEST(BotZCross, ASligNotMadeYetFacingAwayStandsOutItsPauseBeforeItLooks)
{
    SligAt born = ZScene::Slig(1630, false);
    born.mBeatMin = 1280;
    born.mBeatMax = 1630;
    born.mSeen = false;
    born.mZShootDelay = 8;
    born.mZShots = 1;
    born.mFirstPause = 0;
    born.mPauseRight = 0;
    ZScene none(true, 1330, 490);
    EXPECT_EQ(ZLegOverTheOpen(none, {born}).mKind, ZCrossing::Kind::eFail);
    born.mPauseRight = 30;
    ZScene paused(true, 1330, 490);
    const ZCrossing::Answer a = ZLegOverTheOpen(paused, {born});
    EXPECT_NE(a.mKind, ZCrossing::Kind::eFail) << a.mSay;
}

// What a Slig not made yet does depends on how its TLV starts it. The one that chases and disappears (Brain_ChaseAndDisappear: Paramonia 2's, 3595,245, the only one in AO)
// looks at nothing and shoots nothing: it is no Slig of the world. One that listens stands where it is and looks at once, with no pause and no turn.
TEST(BotZCross, ASligNotMadeYetThatChasesAndDisappearsIsNoThreat)
{
    World world;
    Entity e;
    e.mKind = EntityKind::eSlig;
    e.mHalf = true;
    e.mX1 = 3583;
    e.mX2 = 3607;
    e.mY2 = 245;
    e.mInputs[7] = 1;
    e.mInputs[4] = 3000 + 5;
    e.mBeatMin = 3570;
    e.mBeatMax = 3595;
    e.mSligStart = SligStart::ePatrol;
    world.mEntities.push_back(e);
    EXPECT_EQ(world.Threats().size(), 1u);
    world.mEntities[0].mSligStart = SligStart::eChaseAndDisappear;
    EXPECT_EQ(world.Threats().size(), 0u);
}

TEST(BotZCross, ASligNotMadeYetThatListensLooksAtOnceWithNoPause)
{
    SligAt born = ZScene::Slig(1630, false);
    born.mBeatMin = 1280;
    born.mBeatMax = 1630;
    born.mSeen = false;
    born.mZShootDelay = 8;
    born.mZShots = 1;
    born.mPauseLeft = 0;
    born.mPauseRight = 0;
    // (a patrol facing away, at its end, with no pause turns at once and looks along the leg: the leg is refused)
    ZScene patrol(true, 1330, 490);
    EXPECT_EQ(ZLegOverTheOpen(patrol, {born}).mKind, ZCrossing::Kind::eFail);
    // (one that listens never turns from the way it faces: facing away it looks at nothing, the leg goes)
    born.mListens = true;
    ZScene listens(true, 1330, 490);
    const ZCrossing::Answer a = ZLegOverTheOpen(listens, {born});
    EXPECT_NE(a.mKind, ZCrossing::Kind::eFail) << a.mSay;
    // (and facing the leg it looks at once, whatever pauses it has)
    born.mFacingLeft = true;
    born.mPauseLeft = 60;
    ZScene facing(true, 1330, 490);
    EXPECT_EQ(ZLegOverTheOpen(facing, {born}).mKind, ZCrossing::Kind::eFail);
}

// Rupture Farms return's path 11, Lever#2004 (2327..2400 over the floor of 316, sw 114, a spawner of 99 Slogs at 2648 to its right): the Slig#2014 taken over on the floor above it (2313,215)
// has no end of the lever to stand at there: the cell chosen was one of ITS floor in the lever's x range, and it stood there for 2000 frames. From the lever's own floor it is the end away
// from the kennel (the left one, facing right).
TEST(BotClearSlig, TheEndOfALeverFromTheKennelIsOneOfTheLeversOwnFloor)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(2250, 215, 2450, 215, 0));
    in.mLines.push_back(Line(2300, 316, 2700, 316, 0));
    NavGraph g;
    g.Build(in);
    const Entity lever = MakeEntity(EntityKind::eLever, 2004, 2327, 300, 2400, 337);
    const s32 above = g.NodeAt(2313, 215, false);
    const s32 below = g.NodeAt(2338, 316, false);
    ASSERT_GE(above, 0);
    ASSERT_GE(below, 0);
    const std::function<bool(s32)> reach = [](s32) { return true; };
    EXPECT_EQ(ClearSligTask::KennelStand(g, lever, above, false, 1, reach), -1);
    const s32 end = ClearSligTask::KennelStand(g, lever, below, false, 1, reach);
    ASSERT_GE(end, 0);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(end)].mY, 316);
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(end)].mX, 2338);
    // (kennel on the left: the right end)
    const s32 right = ClearSligTask::KennelStand(g, lever, below, false, -1, reach);
    ASSERT_GE(right, 0);
    EXPECT_GT(g.Nodes()[static_cast<std::size_t>(right)].mX, 2363);
    // (the wall of 2338: the far end is not one it can get to: none, and the near end is the old way's)
    const std::function<bool(s32)> pastTheWall = [&g](s32 cell) { return g.Nodes()[static_cast<std::size_t>(cell)].mX > 2338; };
    EXPECT_EQ(ClearSligTask::KennelStand(g, lever, below, false, 1, pastTheWall), -1);
}

TEST(BotZCross, AChaseAndDisappearSligNotMadeYetIsNoWayOverHisLeg)
{
    World world;
    Entity e;
    e.mKind = EntityKind::eSlig;
    e.mHalf = true;
    e.mX1 = 1618;
    e.mX2 = 1642;
    e.mY2 = 150;
    e.mInputs[7] = 1;
    // (delay 8 here: ZScene's open stretch on the Slig's screen is 43 frames, the real leg's 46 with the real delay 30 and a pause of 0 is the same case)
    e.mInputs[4] = 8 * 100 + 3;
    e.mBeatMin = 1605;
    e.mBeatMax = 1630;
    e.mOp = 0;
    e.mSligStart = SligStart::ePatrol;
    world.mEntities.push_back(e);
    ZScene patrol(true, 1330, 490);
    EXPECT_EQ(ZLegOverTheOpen(patrol, world.Threats()).mKind, ZCrossing::Kind::eFail);
    world.mEntities[0].mSligStart = SligStart::eChaseAndDisappear;
    ZScene ender(true, 1330, 490);
    const ZCrossing::Answer a = ZLegOverTheOpen(ender, world.Threats());
    EXPECT_NE(a.mKind, ZCrossing::Kind::eFail) << a.mSay;
    EXPECT_NE(a.mKind, ZCrossing::Kind::eHold) << a.mSay;
}

TEST(BotZCross, ASligNotMadeYetOnTheScreenOfALegsRestIsKnownFromTheMap)
{
    World world;
    Entity e;
    e.mKind = EntityKind::eSlig;
    e.mHalf = true;
    e.mX1 = 548;
    e.mX2 = 572;
    e.mY2 = 150;
    e.mId = 4006;
    e.mInputs[7] = 1;
    e.mInputs[4] = 60 * 100 + 7;
    e.mBeatMin = 520;
    e.mBeatMax = 700;
    e.mSligStart = SligStart::ePatrol;
    world.mEntities.push_back(e);
    ZScene scene;
    const s32 rest = scene.mNav.NodeAt(615, 200, false);
    ASSERT_GE(rest, 0);
    const std::vector<SligAt> sligs = world.Threats();
    ASSERT_EQ(sligs.size(), 1u);
    EXPECT_TRUE(sligs[0].mZShoot);
    EXPECT_FALSE(ZCrossing::IsStop(scene.mNav, ZCrossing::Shooters(scene.mNav, sligs, nullptr), scene.mNav.Nodes()[static_cast<std::size_t>(rest)]));
    // (none known: any open cell is a stop, as it was)
    EXPECT_TRUE(ZCrossing::IsStop(scene.mNav, ZCrossing::Shooters(scene.mNav, {}, nullptr), scene.mNav.Nodes()[static_cast<std::size_t>(rest)]));
}

TEST(BotZCross, ALegsStopIsACoveredCellWhateverTheSligDoes)
{
    for (const bool left : {false, true})
    {
        ZScene scene;
        const SligAt s = ZScene::Slig(520, left);
        SligAt walker = s;
        ZCrossing::Answer a = scene.Ask({walker});
        for (s32 f = 0; f < 600 && a.mKind == ZCrossing::Kind::eHold; f++)
        {
            walker.mX += left ? -1 : 1;
            walker.mX = std::clamp(walker.mX, 240, 615);
            a = scene.Ask({walker});
        }
        ASSERT_EQ(a.mKind, ZCrossing::Kind::eGo) << a.mSay;
        ASSERT_GE(a.mStop, 0);
        const std::vector<SligAt> sligs = {s};
        EXPECT_TRUE(ZCrossing::IsStop(scene.mNav, ZCrossing::Shooters(scene.mNav, sligs, nullptr), scene.mNav.Nodes()[static_cast<std::size_t>(a.mStop)])) << "stop at " << scene.mNav.Nodes()[static_cast<std::size_t>(a.mStop)].mX;
    }
}

TEST(BotClearSlig, TheSideOfALeverIsTheOneWhatItLetsOutComesFrom)
{
    World world;
    const Entity lever = MakeEntity(EntityKind::eLever, 4009, 409, 1150, 447, 1206);
    world.mSlogSpawners.push_back({335, 1205, 203, 12});
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), -1);
    // (spent)
    world.mSlogSpawnersSpent.push_back(true);
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 0);
    world.mSlogSpawnersSpent.clear();
    // (on another floor, or a single Slog)
    world.mSlogSpawners[0] = {335, 1000, 203, 12};
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 0);
    world.mSlogSpawners[0] = {335, 1205, 203, 1};
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 0);
    // (one each side: either end)
    world.mSlogSpawners[0] = {335, 1205, 203, 12};
    world.mSlogSpawners.push_back({600, 1205, 203, 12});
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 0);
    // (only on the right)
    world.mSlogSpawners.erase(world.mSlogSpawners.begin());
    EXPECT_EQ(ClearSligTask::KennelSide(world, lever), 1);
}

// The one test of a stand under Sligs of the background (ZCrossing::IsStop) is the lure's too: a cell in a cover that pins no shooter, or on a screen none
// reaches. The Scrabanian Temple's path 3 (the `any` profile): "Lure Slig#3004 off its screen from 1514,1176" stood on the cell whose box meets the Slig#3010
// where it turns, 16 to 18 deaths; 1539 is the stop.
TEST(BotZCross, ALuresCellUnderAShooterIsAStop)
{
    ZScene scene;
    World world;
    SligAt s = ZScene::Slig(520, true);
    world.mSligs.push_back(s);
    const s32 cover = scene.mNav.NodeAt(340, 200, false);
    const s32 open = scene.mNav.NodeAt(390, 200, false);
    ASSERT_GE(cover, 0);
    ASSERT_GE(open, 0);
    EXPECT_TRUE(Domain::LureCellOk(scene.mNav, world, cover));
    EXPECT_FALSE(Domain::LureCellOk(scene.mNav, world, open));
    // (in every profile)
    EXPECT_FALSE(Domain::LureCellOk(scene.mNav, world, open));
    // (a shooter whose beat turns where his box in the cover meets it: the cover is no stand)
    world.mSligs[0].mBeatMin = 326;
    world.mSligs[0].mY = 200;
    EXPECT_FALSE(Domain::LureCellOk(scene.mNav, world, cover));
    // (none: any cell)
    world.mSligs.clear();
    EXPECT_TRUE(Domain::LureCellOk(scene.mNav, world, open));
}

TEST(BotZCross, TheLeastStandIsTheLeastSeenAndNothingUntilOneIs)
{
    // A Slig that walks to its end, stands that many frames in motion 0 and turns: AO's m3.trace stood 22, 18 and 25 for pauses of
    // 30..59, AE's Barracks 10 (30 fixed) 21..22 and 11..13. The data's figure is not used
    ZScene scene;
    const SligAt probe = ZScene::Slig(615, false);
    EXPECT_EQ(scene.mCross.LeastStand(probe, 0), 0);
    for (const s32 stand : {22, 18, 25})
    {
        SligAt s = ZScene::Slig(612, false);
        for (s32 f = 0; f < 5; f++)
        {
            s.mMotion = 2;
            scene.Ask({s});
        }
        s.mX = 615;
        for (s32 f = 0; f < stand; f++)
        {
            s.mMotion = 0;
            scene.Ask({s});
        }
        s.mMotion = 5;
        scene.Ask({s});
        EXPECT_EQ(scene.mCross.LeastStand(probe, 0), stand == 22 ? 22 : 18);
    }
    EXPECT_EQ(scene.mCross.LeastStand(probe, 0), 18);
}

TEST(BotZCross, NoSligNoBusiness)
{
    ZScene scene;
    EXPECT_EQ(scene.Ask({}).mKind, ZCrossing::Kind::eNone);
    SligAt asleep = ZScene::Slig(450, true);
    asleep.mAsleep = true;
    EXPECT_EQ(scene.Ask({asleep}).mKind, ZCrossing::Kind::eNone);
    // One behind a z cover itself never shoots (Brain_Idle: !IsInZCover(this)): the ledge Slig of Scrabanian Temple 1 is none to wait for
    SligAt covered = ZScene::Slig(450, true);
    covered.mSelfCover = true;
    covered.mMotion = 0;
    covered.mY = 200;
    covered.mBeatMin = 450;
    covered.mBeatMax = 470;
    EXPECT_EQ(scene.Ask({covered}).mKind, ZCrossing::Kind::eNone);
    // (one that walks out of its cover along a wide beat is a shooter still)
    covered.mBeatMin = 240;
    covered.mBeatMax = 615;
    EXPECT_NE(ZScene().Ask({covered}).mKind, ZCrossing::Kind::eNone);
}

TEST(BotZCross, UnderTheLedgeSligFacingRightGoesAndFacingLeftWaits)
{
    // Facing right, 5 frames into its stand (of at least 30): it cannot see him until he is past it and turns after the least stand: the
    // run from 6609 is in the open, past it and in the next cover before its first bullet at sight + 14
    ZLedge right;
    right.Lap(false, 5);
    const ZCrossing::Answer a = right.Ask({ZLedge::Ledge(false, 0)});
    EXPECT_EQ(a.mKind, ZCrossing::Kind::eGo) << a.mSay;
    EXPECT_EQ(a.mGait, Gait::eRun) << a.mSay;
    // Facing left it sees him at once: bullets at 14, 16 .. in the open, aimed 76, 60 behind him and then 44, 28: the fourth would be 2 px
    // off his box. Not a rule that goes: it waits for the other way
    ZLedge left;
    left.Lap(true, 5);
    const ZCrossing::Answer b = left.Ask({ZLedge::Ledge(true, 0)});
    EXPECT_EQ(b.mKind, ZCrossing::Kind::eHold) << b.mSay;
}

TEST(BotZCross, AHeldLegIsKeptUntilPlayedOrFailed)
{
    // A Slig that looks at the leg for ever, and a planner that offers another way each frame (two goals, the same stop between them):
    // the way held for is not changed under the hold: one "hold" line, never two plans taking turns
    ZScene scene(false, 440, 340);
    s32 holdLines = 0;
    std::string last;
    for (s32 f = 0; f < 60; f++)
    {
        scene.mGoal = scene.mNav.NodeAt(f % 2 == 0 ? 440 : 590, 200, false);
        SligAt s = ZScene::Slig(450, true);
        s.mMotion = 0;
        s.mZShootDelay = 1;
        const ZCrossing::Answer a = scene.Ask({s});
        ASSERT_EQ(a.mKind, ZCrossing::Kind::eHold) << a.mSay;
        if (a.mSay.find("hold for") != std::string::npos)
        {
            holdLines++;
            last = a.mSay;
        }
    }
    EXPECT_EQ(holdLines, 1) << last;
}

TEST(BotZCross, AWalkOverAGapIsAimedAtTheWalkedPxNotTheStopsCell)
{
    const std::vector<std::pair<s32, s32>> gaps = {{7792, 8432}};
    const s32 aim = ZCrossing::AimOf(7733, 8457, Gait::eWalk, true, gaps);
    EXPECT_EQ(aim, 7733 + ZCrossing::WalkedPx(7733, 8457, gaps));
    EXPECT_LT(aim, 8457 - 500);
    // Not over a gap, a run, or a way that is not direct: the cell itself
    EXPECT_EQ(ZCrossing::AimOf(7733, 7783, Gait::eWalk, true, gaps), 7783);
    EXPECT_EQ(ZCrossing::AimOf(7733, 8457, Gait::eRun, true, gaps), 8457);
    EXPECT_EQ(ZCrossing::AimOf(7733, 8457, Gait::eWalk, false, gaps), 8457);
    // The way back
    EXPECT_GT(ZCrossing::AimOf(8457, 7733, Gait::eWalk, true, gaps), 7733 + 500);
}

TEST(BotZCross, ARunOverTheGapBetweenScreensIsTimedByTheCellAndBeatsTheWalk)
{
    ZScene scene(true, 1330, 490);
    const std::vector<s32> way = scene.PathFrom(490);
    const std::vector<std::pair<s32, s32>> gaps = ZCrossing::Gaps(scene.mNav);
    ZCrossing::Plan walk;
    ZCrossing::Plan run;
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, way, way.size() - 1, Gait::eWalk, gaps, 0, walk));
    ASSERT_TRUE(ZCrossing::PlanLeg(scene.mNav, way, way.size() - 1, Gait::eRun, gaps, 0, run));
    EXPECT_LT(run.mFrames, walk.mFrames);
    EXPECT_LE(run.mFrames, 100);
}

// Leading: is there ANY state of the Slig from which the leg is certain not to be looked at (Slig#10005 of Rupture Farms' path 18, beat 354..503)
TEST(BotZWindow, EverFits)
{
    const ZWindow::Params p = ZWindow::ParamsFor();
    ZWindow::Slig beat;
    beat.mLeftEnd = 354;
    beat.mRightEnd = 503;
    beat.mPauseLeft = 30;
    beat.mPauseRight = 30;
    ZWindow::Leg wide;
    wide.mXa = 390;
    wide.mXb = 591;
    wide.mScreenLo = 0;
    wide.mScreenHi = 1023;
    // The whole beat and both sides of it, 81 frames: in no state
    EXPECT_FALSE(ZWindow::EverFits(beat, wide, p, 81));
    // The 6 frames left of the whole beat: in some
    ZWindow::Leg left;
    left.mXa = 293;
    left.mXb = 327;
    left.mScreenLo = 0;
    left.mScreenHi = 1023;
    EXPECT_TRUE(ZWindow::EverFits(beat, left, p, 6));
    // A beat that is not known: nothing is certain
    ZWindow::Slig unknown;
    EXPECT_FALSE(ZWindow::EverFits(unknown, left, p, 6));
}

// At a stop but still walking (in from a screen they do not watch): to rest on the stop's cell first, then the hold. Held walking, he slides out
// of the cover and the way out of the open is gone at once with no window (Rupture Farms' path 18, back from 1389: held at 615, slid to 590, shot at 415)
TEST(BotZCross, ComingInWalkingHeIsFirstBroughtToRestOnTheStop)
{
    ZScene scene;
    SligAt atItsEnd = ZScene::Slig(240, true);
    atItsEnd.mMotion = 0;
    atItsEnd.mZShootDelay = 1;
    const s32 stopX = scene.mNav.Nodes()[scene.mCur].mX;
    scene.mAbe.mMove = Move::eWalk;
    const ZCrossing::Answer rest = scene.Ask({atItsEnd});
    ASSERT_EQ(rest.mKind, ZCrossing::Kind::eGo);
    EXPECT_TRUE(rest.mDirect);
    EXPECT_EQ(rest.mAim, stopX);
    EXPECT_EQ(rest.mStop, scene.mCur);
    // At rest on it: the hold
    scene.Place(stopX);
    EXPECT_EQ(scene.Ask({atItsEnd}).mKind, ZCrossing::Kind::eHold);
}

// Leading, only "no first sight" passes a leg: a Slig that sees the leg at once but fires after the leg is covered again (a long z delay) lets
// him go alone (W6's second half) and holds the pair (a bullet meant for him finds the Mudokon at his x, with no cover test)
TEST(BotZCross, LeadingOnlyNoFirstSightPasses)
{
    SligAt looksNow = ZScene::Slig(300, false);
    looksNow.mZShootDelay = 90;
    ZScene alone;
    EXPECT_EQ(alone.Ask({looksNow}).mKind, ZCrossing::Kind::eGo);
    ZScene pair;
    pair.mAbe.mFrame = 0;
    std::vector<s32> way;
    pair.mNav.FindPath(pair.mCur, pair.mGoal, [](const NavEdge& e) { return e.mCost; }, way);
    ASSERT_FALSE(way.empty());
    EXPECT_EQ(pair.mCross.Ask(pair.mNav, pair.mAbe, {looksNow}, way, pair.mCur, 0, true).mKind, ZCrossing::Kind::eHold);
}

// AO: the walk first: a leg a walk fits is gone at a walk, a run only when no walk has its window (the Scrabanian Temple 1's 4636 -> 5360)
TEST(BotZCross, AWalkThatFitsIsTakenBeforeARun)
{
    // From 540 in the open to the cover of 1290..1390 (750 px, the pilot runs that): a Slig slow to look, so the walk fits the window too
    SligAt slow = ZScene::Slig(300, false);
    slow.mZShootDelay = 90;
    ZScene scene(true, 1340, 540);
    ZCrossing::Answer a = scene.Ask({slow});
    for (s32 i = 0; i < 6 && a.mKind == ZCrossing::Kind::eGo && a.mSay.rfind("ZCrossing: go", 0) != 0; i++)
    {
        a = scene.Ask({slow});
    }
    ASSERT_EQ(a.mKind, ZCrossing::Kind::eGo);
    EXPECT_EQ(a.mGait, Gait::eWalk);
    EXPECT_GT(std::abs(scene.mNav.Nodes()[a.mStop].mX - 540), 125);
}

// AO: a run is let go only above the pilot's threshold (a leg of a hundred px is walked), and does not end at a stop whose cover the slide of
// kRunStop behind it leaves (Scrabanian Temple 1: 5385 in the cover 5338..5422, a run to it slid over the edge)
TEST(BotZCross, ARunLegEndsAtRestOnItsStop)
{
    // A cover 400..700: a stop at 450 slides 56 on to 506 (in), a stop at 660 to 716 (out of the cover: over its end); going left, 660 -> 604 is in
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mZBodyScale = 100;
    in.mLines.push_back(Line(240, 200, 1000, 200, 0));
    NavFeature rock = Feature(FeatureKind::eZCover, 400, 140, 700, 202);
    rock.mAnyScale = true;
    in.mFeatures.push_back(rock);
    NavGraph nav;
    nav.Build(in);
    // Every covered cell: the run's slide is kept in the cover exactly when the box 56 on is covered, and both kinds are there
    s32 kept = 0;
    s32 lost = 0;
    for (const NavNode& n : nav.Nodes())
    {
        if (!ZCrossing::Covered(nav, n))
        {
            continue;
        }
        for (const s32 dir : {-1, 1})
        {
            const bool stays = ZCrossing::RunSlideStaysCovered(nav, n, dir);
            EXPECT_EQ(stays, ZCrossing::StandingCovered(nav, n.mX + dir * ZCrossing::kRunStop, n.mY));
            kept += stays ? 1 : 0;
            lost += stays ? 0 : 1;
        }
    }
    EXPECT_GT(kept, 0);
    EXPECT_GT(lost, 0);
    // (a stop that is no cover has no slide to keep in)
    EXPECT_TRUE(ZCrossing::RunSlideStaysCovered(nav, nav.Nodes()[0], 1) || ZCrossing::Covered(nav, nav.Nodes()[0]));
}

// AO: a flying mine that goes round over a ZCrossing leg is a step-by-step leg, not a run into it (Scrabanian 6: the run 3437 -> 3687 met the
// mine at 3543 coming the other way: dead at 3487 on every retry)
TEST(BotZCross, AMineOverTheLegIsNotRunInto)
{
    ::Bot::BombCycle::Seen mine;
    mine.mX = 3543 * 256;
    mine.mY = 1752 * 256;
    EXPECT_TRUE(::Bot::GoToTask::MineOnLeg({mine}, 3437, 3687, 1766));
    mine.mX = 4400 * 256;
    EXPECT_FALSE(::Bot::GoToTask::MineOnLeg({mine}, 3437, 3687, 1766));
    mine.mX = 3543 * 256;
    mine.mY = 1300 * 256;
    EXPECT_FALSE(::Bot::GoToTask::MineOnLeg({mine}, 3437, 3687, 1766));
    EXPECT_FALSE(::Bot::GoToTask::MineOnLeg({}, 3437, 3687, 1766));
}

TEST(BotAoPlateAmbush, TheRunsCellsComeFromTheSwitchTheRocksAndTheScreensEdge)
{
    NavGraph g;
    std::vector<Entity> rocks;
    const PlateAmbushRules::Cells c = PlateCells(g, rocks);
    EXPECT_EQ(4361, c.mEdgeX);
    EXPECT_EQ(3537, c.mRunX);
    EXPECT_EQ(3437, c.mTunnelX);
    EXPECT_EQ(3562, c.mRockX);
    // (a rock gone is not the nearest)
    rocks[0].mGone = true;
    const s32 back = NodeNear(g, 3612, 1293);
    const s32 past = NodeNear(g, 4561, 1293);
    const s32 on = NodeNear(g, 3412, 1293);
    const PlateAmbushRules::Cells d = PlateAmbushRules::CellsOf(g, rocks, back, past, on, 1);
    EXPECT_EQ(3615, d.mRockX);
    EXPECT_EQ(3587, d.mRunX);
}

// The roll over the switch is begun when the nearest runner is within 7 px a frame of the 16 frames of the rock's fall and the 4 of his
// roll onto the switch, and 50 past the rock's middle: measured, rock 1 takes both at 3655..3703 as he crosses the switch, two frames
// later is too late. A Paramite that hisses, or patrols, or on another floor, is no runner.
TEST(BotAoPlateAmbush, TheRollOntoTheSwitchIsBegunWhenTheNearestRunnerWillBeUnderTheRock)
{
    NavGraph g;
    std::vector<Entity> rocks;
    const PlateAmbushRules::Cells c = PlateCells(g, rocks);
    ParamiteAt runner;
    runner.mId = 1;
    runner.mX = 3781;
    runner.mY = 1293;
    runner.mMotion = 3;
    runner.mBrain = 2;
    runner.mSub = 7;
    runner.mFacesLeft = true;
    std::vector<ParamiteAt> pack{runner};
    EXPECT_TRUE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
    pack[0].mX = 3790;
    EXPECT_FALSE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
    // (hissing, not yet running)
    pack[0].mX = 3700;
    pack[0].mSub = 3;
    EXPECT_FALSE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
    // (a patrol, not after him)
    pack[0].mSub = 7;
    pack[0].mBrain = 0;
    EXPECT_FALSE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
    // (on another floor)
    pack[0].mBrain = 2;
    pack[0].mY = 1178;
    EXPECT_FALSE(PlateAmbushRules::RollNow(pack, 1293, c, 1));
}

// The third hisses and runs 40 frames after its hiss began: he steps back onto the switch as its hiss's last motion (17) begins
TEST(BotAoPlateAmbush, HeStepsOntoTheSwitchAsTheThirdsHissEnds)
{
    ParamiteAt third;
    third.mId = 3;
    third.mX = 3687;
    third.mY = 1293;
    third.mBrain = 2;
    third.mSub = 3;
    third.mMotion = 16;
    std::vector<ParamiteAt> pack{third};
    EXPECT_FALSE(PlateAmbushRules::Cue(pack, 1293));
    pack[0].mMotion = 17;
    EXPECT_TRUE(PlateAmbushRules::Cue(pack, 1293));
    pack[0].mBrain = 0;
    EXPECT_FALSE(PlateAmbushRules::Cue(pack, 1293));
}

TEST(BotAoSligs, EveryActionThatKillsAChaseSpawnersSligGivesItsScreensFloors)
{
    World world;
    Entity spawner = MakeEntity(EntityKind::eSlig, 3005, 3264, 190, 3288, 213);
    spawner.mSwitch = 172;
    spawner.mInputs[0] = 1;
    world.mEntities.push_back(spawner);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 4000, 3000, 190, 3024, 213));
    const Goap::Fact spawn{Key::Switch(World::ChaseSpawnSwitch(3005)), 1};
    const Goap::Fact zone{Key::Switch(World::ChaseZoneSwitch(3005)), 1};
    const auto actions = [] {
        return std::vector<Goap::Action>{Act("Take over Slig#3005 and burst it from 3462,214", {}, {{Key::Mud(3005), 2}}, 600), Act("Take over Slig#4000 and burst it", {}, {{Key::Mud(4000), 2}}, 600),
                                         Act("Walk", {}, {{7, 1}}, 1)};
    };
    std::vector<Goap::Action> ao = actions();
    Domain::GiveChaseKillsTheirFloors(world, false, ao);
    EXPECT_NE(std::find(ao[0].mEffects.begin(), ao[0].mEffects.end(), spawn), ao[0].mEffects.end());
    EXPECT_NE(std::find(ao[0].mEffects.begin(), ao[0].mEffects.end(), zone), ao[0].mEffects.end());
    EXPECT_EQ(ao[1].mEffects.size(), 1u);
    EXPECT_EQ(ao[2].mEffects.size(), 1u);
    std::vector<Goap::Action> ae = actions();
    Domain::GiveChaseKillsTheirFloors(world, true, ae);
    EXPECT_EQ(ae[0].mEffects.size(), 1u);
}

TEST(BotDisarm, DISABLED_AUxbStandIsDearerByDistanceOnlyInAbesOwnRegion)
{
    NavInput in = UxbBeatFloor();
    in.mLines.push_back(Line(2200, 319, 2500, 319, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity uxb = MakeEntity(EntityKind::eUxb, 7005, 1328, 300, 1352, 319);
    uxb.mSwitch = 8005;
    world.mEntities.push_back(uxb);
    const s32 near = g.NodeAt(1264, 319, false);
    const s32 away = g.NodeAt(2200, 319, false);
    ASSERT_GE(near, 0) << g.Text();
    ASSERT_GE(away, 0) << g.Text();
    const auto costs = [&](s32 abe)
    {
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        std::set<s32> c;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Turn off UXB") == 0)
            {
                c.insert(a.mCost);
            }
        }
        return c;
    };
    EXPECT_EQ(costs(near).size(), 2u);
    EXPECT_EQ(costs(away).size(), 1u);
}

// Zulag 9's third office (any): the Slig lever 9015's spawner drops is seen on the floor of lever 9006, and the Glukkon has it pull the lever: the Slig is one of those seen
// awake on that floor and screen, whatever is being done.
TEST(BotGlukkon, ASligSeenOnTheLeversFloorIsOneItCanBeToldToPull)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 600, 300, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SligAt seen;
    seen.mX = 340;
    seen.mY = 300;
    world.mSligs.push_back(seen);
    SligAt asleep = seen;
    asleep.mAsleep = true;
    SligAt otherFloor = seen;
    otherFloor.mY = 100;
    world.mSligs.push_back(asleep);
    world.mSligs.push_back(otherFloor);
    const Entity lever = MakeEntity(EntityKind::eLever, 9006, 300, 276, 324, 300);
    const std::vector<s32> xs = Domain::SligsSeenOnTheFloorOf(g, world, lever);
    ASSERT_EQ(xs.size(), 1u);
    EXPECT_EQ(xs[0], 340);
}

// The Brewery's path 14 (Zulag 14; AE `any`, 2 of 6 left): the lock opened with one of the Sligs it was to kill alive is not "done": the action's result is the lock open
// and those Sligs gone. A lost Slig with one alive is a failure that says who is alive, so that the plan calls the next Slig.
// The spawner's switch as the game has it, for every profile: with its gate opened for good the switch the bot kept said "on" and the lever was never pulled again.
TEST(BotSligLock, TheSwitchOfASpawnerIsReadAsTheGameHasIt)
{
    World world;
    world.mGatesGone[7] = 1;
    world.mSwitches[7] = 0;
    EXPECT_EQ(world.Switch(7), 1);
    EXPECT_FALSE(SligLockTask::SpawnerSwitchOn(world, 7));
    world.mSwitches[7] = 1;
    EXPECT_TRUE(SligLockTask::SpawnerSwitchOn(world, 7));
}

// The Brewery's path 14 (Zulag 14; AE `any`, 2 of 6 left): the lock opened with one of the Sligs it was to kill alive is not "done": the action's result is the lock open
// and those Sligs gone. A lost Slig with one alive is a failure that says who is alive, so that the plan calls the next Slig.
TEST(BotSligLock, TheKillPartIsDoneOnlyWithTheSligsGone)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 8005, 100, 76, 124, 100));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 8006, 200, 76, 224, 100));
    const std::vector<u32> kill{8005, 8006};
    EXPECT_EQ(SligLockTask::KillsAlive(world, kill).size(), 2u);
    world.mEntities[0].mGone = true;
    ASSERT_EQ(SligLockTask::KillsAlive(world, kill).size(), 1u);
    EXPECT_EQ(SligLockTask::KillsAlive(world, kill)[0], 8006u);
    world.mGotRidOf.insert(8006);
    EXPECT_TRUE(SligLockTask::KillsAlive(world, kill).empty());
}
