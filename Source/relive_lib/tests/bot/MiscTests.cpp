#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../../AliveLibAE/InvisibleEffect.hpp"
#include "../../Bot/Facts/Throws.hpp"

// ---- the open piece of a way down onto a Slig's floor (OpenPiece, research/ae_mines5_plan.md) ----

// The Mines' path 5: a ledge at 2312,620 over the floor of 720 where the mine car stands at 2287, two Sligs on 2550..2775 (stops two cells
// short), his screen 2250..2625
static const OpenPiece::Screen kMinesScreen = {2250, 2625};

static OpenPiece::Slig PieceSlig(s32 x, bool left, s32 motion, s32 pause, s32 now = -1)
{
    OpenPiece::Slig z;
    z.mX = x;
    z.mFacingLeft = left;
    z.mLeftEnd = 2550;
    z.mRightEnd = 2775;
    z.mPhase = OpenPiece::PhaseOf(motion, std::abs(x - 2550) <= 50 || std::abs(x - 2775) <= 50);
    z.mPauseLeft = pause;
    z.mPauseRight = pause;
    z.mPauseNow = now;
    return z;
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

// The edges of the way down from the ledge: the let-down at the hoist, the hop off its end, then the way along the floor to the car
struct MinesWays
{
    NavGraph mNav;
    std::vector<s32> mLetDown;
    std::vector<s32> mHop;
};

static void BuildMinesWays(MinesWays& w, bool car)
{
    w.mNav.Build(MinesFiveInput());
    const NavGraph& g = w.mNav;
    s32 letDown = -1;
    s32 hop = -1;
    for (std::size_t i = 0; i < g.Edges().size(); i++)
    {
        const NavEdge& e = g.Edges()[i];
        const NavNode& from = g.Nodes()[static_cast<std::size_t>(e.mFrom)];
        const NavNode& to = g.Nodes()[static_cast<std::size_t>(e.mTo)];
        if (from.mY < 650 && to.mY > 700)
        {
            if (e.mKind == EdgeKind::eHoistDown)
            {
                letDown = static_cast<s32>(i);
            }
            if (e.mKind == EdgeKind::eHop && hop < 0 && to.mX > from.mX)
            {
                hop = static_cast<s32>(i);
            }
        }
    }
    (void)car;
    ASSERT_GE(letDown, 0) << g.Text();
    ASSERT_GE(hop, 0) << g.Text();
    const s32 carNode = g.NodeAt(2287, 720, false);
    for (const s32 first : {letDown, hop})
    {
        std::vector<s32> rest;
        ASSERT_TRUE(g.FindPath(g.Edges()[static_cast<std::size_t>(first)].mTo, carNode, nullptr, rest)) << g.Text();
        std::vector<s32>& path = first == letDown ? w.mLetDown : w.mHop;
        path.push_back(first);
        path.insert(path.end(), rest.begin(), rest.end());
    }
}

static Entity MineCarAt2287()
{
    return MakeEntity(EntityKind::eMineCar, 2000, 2262, 680, 2312, 720);
}

class EffectSayHelloTask final : public Task
{
public:
    std::string Name() const override
    {
        return "say hello";
    }
    TaskStep Next(::Bot::Bot&, const std::string&) override
    {
        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
    }
};

// Drives an EffectCheck frame by frame: bits(f) pressed, world/abe changed by step(f) before each frame. The failures.
static std::vector<Expect> RunEffects(EffectCheck& check, bool isAe, World& world, AbeState& abe, u32 from, u32 to, const std::function<u32(u32)>& bits,
                                      const std::function<void(u32)>& step)
{
    std::vector<Expect> failed;
    for (u32 f = from; f < to; f++)
    {
        abe.mFrame = f;
        step(f);
        check.Frame(abe, world, bits(f), failed);
    }
    return failed;
}

static AbeState EffectAbe()
{
    AbeState abe;
    abe.mValid = true;
    abe.mMove = Move::eIdle;
    abe.mX = 400;
    abe.mY = 100;
    abe.mOnGround = true;
    return abe;
}

// ---- The paths of a level ----

TEST(BotLevel, CountsThePathsToTheWayOut)
{
    // 1 -> 2 -> 3 -> another level, with 7 a dead end off 1 that only leads back
    std::vector<PathSummary> paths(4);
    paths[0].mPath = 1;
    paths[0].mExits = {{5, 2}, {5, 7}};
    paths[1].mPath = 2;
    paths[1].mExits = {{5, 3}};
    paths[2].mPath = 3;
    paths[2].mExits = {{6, 1}};
    paths[3].mPath = 7;
    paths[3].mMudokons = 12;
    paths[3].mExits = {{5, 1}};
    LevelGraph level;
    level.Build(5, paths);
    EXPECT_EQ(level.Distance(3), 0);
    EXPECT_EQ(level.Distance(2), 1);
    EXPECT_EQ(level.Distance(1), 2);
    EXPECT_EQ(level.Distance(7), 3);
    EXPECT_EQ(level.Distance(9), -1);
    EXPECT_EQ(level.Mudokons(7), 12);
    EXPECT_EQ(level.Mudokons(1), 0);
}

TEST(BotLevel, APathWhoseWayOutOfTheLevelIsShutIsMeasuredByItsOtherWays)
{
    LevelGraph level = LobbyLevel();
    EXPECT_EQ(level.Distance(2), 0);
    EXPECT_EQ(level.Distance(9), 1);
    // Its own door out is not to be had: one path away, through 5
    EXPECT_TRUE(level.Shut(2));
    EXPECT_EQ(level.Distance(2), 1);
    // Nor is the door to 5: two away, through the junction
    EXPECT_TRUE(level.Shut(2));
    EXPECT_EQ(level.Distance(2), 2);
    EXPECT_EQ(level.Distance(9), 1);
    EXPECT_EQ(level.Distance(5), 0);
}

TEST(BotLevel, TheOnlyWayOutShutGoesRoundThroughAPathThatLeadsBackIn)
{
    std::vector<PathSummary> paths(5);
    paths[0].mPath = 5;
    paths[0].mExits = {{9, 16}, {5, 2}, {5, 10}};
    paths[1].mPath = 2;
    paths[1].mExits = {{5, 9}, {5, 5}};
    paths[2].mPath = 10;
    paths[2].mExits = {{5, 5}, {5, 2}};
    paths[3].mPath = 9;
    paths[3].mExits = {{5, 3}};
    paths[4].mPath = 3;
    paths[4].mExits = {{5, 9}};
    LevelGraph level;
    level.Build(5, paths);
    EXPECT_EQ(level.Distance(5), 0);
    EXPECT_EQ(level.Distance(10), 1);
    EXPECT_TRUE(level.Shut(5));
    EXPECT_EQ(level.Distance(5), 1);
    EXPECT_EQ(level.Distance(10), 0);
    EXPECT_EQ(level.Distance(2), 0);
    EXPECT_FALSE(level.Shut(5));
    EXPECT_EQ(level.Distance(5), 1);
    EXPECT_EQ(level.Distance(10), 0);
    EXPECT_EQ(level.Distance(2), 0);
    level.Build(5, paths);
    EXPECT_EQ(level.Distance(5), 0);
}

// AO, saving them: the Rupture Farms return's path 11 on seed 3 (aosa/bn3). Its way out of the level, to path 6 of level 2024,
// planned on coming in, wanted the Slig taken over to pull the kennel levers of 114 and 113 and shoot their Slogs; a Slog got it,
// both levers pulled, the Slogs loose: no way to the end. Shut, the level went "on through its other paths" into path 14, whose
// other ways were all shut, and it was STUCK there for good. Now: back to the last save before the visit, a stuck, to try it again
// (the visit's own first save was after the take-over: none is made till he stands, and he walked straight to it).
TEST(BotLevel, TheLevelsWayOutShutOnAVisitThatPlannedItGoesBackToBeforeTheVisit)
{
    std::vector<PathSummary> paths(4);
    paths[0].mPath = 11;
    paths[0].mExits = {{2025, 14}, {2024, 6}};
    paths[1].mPath = 14;
    paths[1].mExits = {{2025, 4}, {2025, 11}, {2025, 13}};
    paths[2].mPath = 4;
    paths[2].mExits = {{2025, 14}, {2025, 8}};
    paths[3].mPath = 13;
    paths[3].mExits = {{2025, 14}};
    LevelGraph level;
    level.Build(2025, paths);
    ASSERT_EQ(level.Distance(11), 0);
    ASSERT_EQ(level.Distance(14), 1);
    const s32 k11 = 2025011;
    const s32 k14 = 2025014;
    // (path 14's save, then path 11's first on coming in and one after the Slig was lost)
    const std::vector<s32> saves{k14, k14, k11, k11};
    EXPECT_TRUE(::Bot::Bot::ShutGoesBack(true, level, 11, true, saves, k11, 0));
    EXPECT_TRUE(::Bot::Bot::ShutGoesBack(true, level, 11, true, saves, k11, 1));
    // (twice is enough: then on through the other paths, as before)
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(true, level, 11, true, saves, k11, 2));
    // (not planned on this visit: a hub's way out shut from the start, gone into first for its other ways; the Stock Yards')
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(true, level, 11, false, saves, k11, 0));
    // (one save of the visit only, the one after the Slig was lost, as on seed 3: the one before it is gone back to)
    EXPECT_TRUE(::Bot::Bot::ShutGoesBack(true, level, 11, true, {k14, k14, k11}, k11, 0));
    // (no save from before the visit: nothing to go back to)
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(true, level, 11, true, {k11, k11}, k11, 0));
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(true, level, 11, true, {}, k11, 0));
    // (a path not the level's way out: path 14)
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(true, level, 14, true, {k11, k14, k14}, k14, 0));
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(false, level, 11, true, saves, k11, 0));
    // (the level graph itself not changed by the look)
    EXPECT_EQ(level.Distance(11), 0);
    // (the only way out, with no path that leads back into it: Shut has nothing to go round by, so nor is there a going back)
    std::vector<PathSummary> lone(2);
    lone[0].mPath = 5;
    lone[0].mExits = {{9, 16}, {5, 3}};
    lone[1].mPath = 3;
    LevelGraph alone;
    alone.Build(5, lone);
    EXPECT_FALSE(::Bot::Bot::ShutGoesBack(true, alone, 5, true, {5003, 5005, 5005}, 5005, 0));
}

TEST(BotLevel, TheOnlyWayOutShutWithNoWayBackInStaysAsItWas)
{
    std::vector<PathSummary> paths(2);
    paths[0].mPath = 5;
    paths[0].mExits = {{9, 16}, {5, 3}};
    paths[1].mPath = 3;
    LevelGraph level;
    level.Build(5, paths);
    EXPECT_FALSE(level.Shut(5));
    EXPECT_EQ(level.Distance(5), 0);
    EXPECT_EQ(level.Distance(3), -1);
}

TEST(BotLevel, ASwitchADoorOfAnotherPathWantsIsWhatASidePathIsFor)
{
    const LevelGraph level = HubLevel();
    // In 10: the hub wants 116 and 218, 14's door wants 208 (its own door's want is no one else's)
    EXPECT_EQ(level.Wanted(10), (std::vector<s32>{116, 208, 218}));
    // (in the hub nothing is: its own door's are not "elsewhere", and the doors of the paths around it are
    // farther from the level's end than it is)
    EXPECT_TRUE(level.Wanted(2).empty());
    EXPECT_EQ(level.Wanted(12), (std::vector<s32>{116, 208, 218}));
    EXPECT_EQ(level.Errands(10), (std::vector<s32>{116}));
    EXPECT_EQ(level.Errands(9), (std::vector<s32>{208}));
    EXPECT_EQ(level.Errands(14), (std::vector<s32>{218}));
    EXPECT_TRUE(level.Errands(7).empty());
    EXPECT_TRUE(level.Errands(2).empty());
}

TEST(BotLevel, FromAHubTheWaysToWhatItsDoorWantsAreTheWaysOut)
{
    const LevelGraph level = HubLevel();
    std::set<std::pair<s32, s32>> done;
    const auto open = [&done](s32 path, s32 sw)
    {
        return done.count({path, sw}) == 0;
    };
    // 10 sets one, 9 sets one for 14 and leads to 14; not 7 (nothing wanted there) and not back to 1
    EXPECT_EQ(level.ErrandExits(2, open), (std::set<s32>{9, 10}));
    done.insert({10, 116});
    EXPECT_EQ(level.ErrandExits(2, open), (std::set<s32>{9}));
    // In 9 with its own done: on to 14, not back through the hub whose door it is for
    done.insert({9, 208});
    EXPECT_EQ(level.ErrandExits(2, open), (std::set<s32>{9}));
    EXPECT_EQ(level.ErrandExits(9, open), (std::set<s32>{14}));
    done.insert({14, 218});
    EXPECT_TRUE(level.ErrandExits(2, open).empty());
    EXPECT_TRUE(level.ErrandExits(9, open).empty());
    // From the path before the hub nothing is seen through it
    done.clear();
    EXPECT_TRUE(level.ErrandExits(1, open).empty());
    EXPECT_TRUE(level.ErrandExits(7, open).empty());
    // What is to be set where he is is not a reason to go out and come back in
    EXPECT_TRUE(level.ErrandExits(10, open).empty());
}

TEST(BotLevel, AWellOnTheAlwaysOnSwitchLeadsOnlyWhereItsOnSideDoes)
{
    const NavFeature always = ExpressWell(1, 1, -1);
    PathSummary saving;
    GameView::SummaryExits(always, true, saving);
    EXPECT_TRUE(saving.mExits.empty());
    PathSummary other;
    GameView::SummaryExits(always, false, other);
    EXPECT_EQ(other.mExits, (std::vector<std::pair<s32, s32>>{{6, 1}}));
    // a switch of its own: both sides, and the want kept
    const NavFeature own = ExpressWell(100, 1, 7);
    PathSummary both;
    GameView::SummaryExits(own, true, both);
    EXPECT_EQ(both.mExits, (std::vector<std::pair<s32, s32>>{{6, 1}, {6, 7}}));
    ASSERT_EQ(both.mWants.size(), 1u);
    EXPECT_EQ(both.mWants[0].mSwitch, 100);
}

TEST(BotLevel, AWellsOffSideIsNoWayOutWithItsSwitchAlwaysOn)
{
    EXPECT_TRUE(NavGraph::WellLeadsOut(ExpressWell(0, 1, 7), false));
    EXPECT_FALSE(NavGraph::WellLeadsOut(ExpressWell(1, 1, 7), false));
    EXPECT_TRUE(NavGraph::WellLeadsOut(ExpressWell(100, 1, 7), false));
    EXPECT_FALSE(NavGraph::WellLeadsOut(ExpressWell(0, 1, 7), true));
    EXPECT_TRUE(NavGraph::WellLeadsOut(ExpressWell(1, 1, 7), true));
    EXPECT_TRUE(NavGraph::WellLeadsOut(ExpressWell(100, 1, 7), true));
    EXPECT_FALSE(NavGraph::WellLeadsOut(ExpressWell(100, 1, -1), true));
}

TEST(BotLevel, FromAPathOffTheHubAnotherPathsErrandIsNotAWayOut)
{
    // the hub 7 has a door to 9 that wants 110 (path 1 sets it) and 203 (path 5 sets it, done)
    const auto build = [](bool phantom)
    {
        std::vector<PathSummary> paths(4);
        paths[0].mPath = 7;
        paths[0].mExits = {{6, 1}, {6, 5}, {6, 9}, {13, 11}};
        paths[0].mWants = {{13, 11, 110}, {13, 11, 203}};
        paths[1].mPath = 1;
        paths[1].mExits = {{6, 7}};
        paths[1].mSets = {110};
        paths[2].mPath = 5;
        paths[2].mExits = {{6, 7}};
        if (phantom)
        {
            paths[2].mExits.push_back({6, 1});
        }
        paths[2].mSets = {203};
        paths[3].mPath = 9;
        paths[3].mExits = {{6, 7}};
        LevelGraph level;
        level.Build(6, paths);
        return level;
    };
    const auto open = [](s32 path, s32 sw)
    {
        return !(path == 5 && sw == 203);
    };
    EXPECT_TRUE(build(false).ErrandExits(5, open).empty());
    // the way a well that leads nowhere gave him: the errand to path 1, which nothing in path 5 leads to
    EXPECT_EQ(build(true).ErrandExits(5, open), (std::set<s32>{1}));
}

TEST(BotLevel, ADoorBackToALevelHeHasBeenInWantsNothing)
{
    std::vector<PathSummary> paths(2);
    paths[0].mPath = 2;
    paths[0].mExits = {{13, 11}, {6, 10}, {4, 3}};
    paths[0].mWants = {{4, 3, 50}};
    paths[1].mPath = 10;
    paths[1].mExits = {{6, 2}};
    paths[1].mSets = {50};
    LevelGraph level;
    level.Build(6, paths);
    EXPECT_EQ(level.Errands(10), (std::vector<s32>{50}));
    level.Build(6, paths, {4});
    EXPECT_TRUE(level.Errands(10).empty());
}

TEST(BotLevel, APathWithNoOtherWayStaysAsItWas)
{
    LevelGraph level = LobbyLevel();
    EXPECT_TRUE(level.Shut(2));
    EXPECT_TRUE(level.Shut(2));
    // From the junction the ways on are to 3 and 4: with them shut there is only the way back to the lobby, which
    // leads nowhere but here. Nothing changes.
    EXPECT_FALSE(level.Shut(9));
    EXPECT_EQ(level.Distance(9), 1);
    EXPECT_EQ(level.Distance(2), 2);
    // (3's own way out shut, it is two from the end: back through the junction to 4)
    EXPECT_TRUE(level.Shut(3));
    EXPECT_EQ(level.Distance(3), 2);
    // And one the level does not know is not shut
    EXPECT_FALSE(level.Shut(77));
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

TEST(Bot, NoteSligTurn_SeenBothWaysThenWaitingForANoise)
{
    SligAt slig;
    slig.mIdleLeftNow = 40;
    s32 bits = 0;
    slig.mFacingLeft = true;
    BotTestAccess::NoteSligTurn(bits, slig);
    EXPECT_FALSE(slig.mSeenToTurn);
    slig.mFacingLeft = false;
    BotTestAccess::NoteSligTurn(bits, slig);
    EXPECT_TRUE(slig.mSeenToTurn);
    slig.mWaitsForNoise = true;
    slig.mIdleLeftNow = 0;
    BotTestAccess::NoteSligTurn(bits, slig);
    EXPECT_EQ(bits, 0);
    EXPECT_FALSE(slig.mSeenToTurn);
    slig.mWaitsForNoise = false;
    slig.mIdleLeftNow = 40;
    BotTestAccess::NoteSligTurn(bits, slig);
    EXPECT_FALSE(slig.mSeenToTurn);
}

// OpenPiece step 1: a Slig walks 25/9 px a frame at full size: one 112 px beyond the screen's edge, walking at it, is on it in 40 frames
// (the bot counted 2 and 2.4 px a frame: 56 and 46)
TEST(BotOpenPiece, SligWalk_FullSizeIs25Over9)
{
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2624 + 112, true, 2, 30), kMinesScreen), 40);
    EXPECT_EQ(OpenPiece::Walk(25, false), 9);
    // half size: half the pace
    EXPECT_EQ(OpenPiece::Walk(25, true), 18);
    // one off the screen walking away: to its end (two cells short), its least stand, and back to the edge
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2700, false, 2, 30), kMinesScreen), OpenPiece::Walk(25, false) + 30 + OpenPiece::kTurn + OpenPiece::Walk(101, false));
    // on the screen, or in a shot, a word, a run or a slide: nothing is certain
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 0, 220), kMinesScreen), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2700, false, 28, 30), kMinesScreen), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2700, false, 4, 30), kMinesScreen), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2700, false, 8, 30), kMinesScreen), 0);
    // a stand at the far end: what is left of it, then the walk back
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2737, false, 0, 30, 20), kMinesScreen), 20 + OpenPiece::kTurn + OpenPiece::Walk(2737 - 2624, false));
}

// OpenPiece, a Slig on his screen with its back to all of the piece, stood out a timer that is read (the Mines' A at 2587, 220 frames; a
// Slig that turns where it stands by its timer, Bonewerkz' landing): certain for what is left of it and its turn, and for no other state of
// one on the screen. (Hop down onto a Slig's back: the old HopOnBack and SligBehindWayOn did this by hand.)
TEST(BotOpenPiece, AStandWithItsBackTurnedOnTheScreenIsCertainForTheTimerLeft)
{
    const OpenPiece::Screen piece = {2250, 2625, 2287, 2312};
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 0, 220, 200), piece), 200 + OpenPiece::kTurn);
    // facing him, or no timer read, or walking, or in a turn: nothing
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, true, 0, 220, 200), piece), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 0, 220, -1), piece), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 2, 220, 200), piece), 0);
    EXPECT_EQ(OpenPiece::FramesCertain(PieceSlig(2587, false, 5, 220, 200), piece), 0);
    // a Slig with no beat that turns on the spot by its timer (IdleLeftNow), its back to him
    OpenPiece::Slig spot;
    spot.mX = 2400;
    spot.mFacingLeft = false;
    spot.mPhase = OpenPiece::Phase::eStand;
    spot.mIdleNow = 90;
    EXPECT_EQ(OpenPiece::FramesCertain(spot, piece), 90 + OpenPiece::kTurn);
}

// OpenPiece step 1, the twelve moments of research/ae_mines5_plan.md section 11a (each W: the Sligs 3 frames before the Down press that
// begins the let-down, the trace of lt/relive_comb2r; A has stood 220, B 30..59; the trace carries no stand timer). The ones that were shot
// (W 150, 200, 400) are refused. So are the other nine: in each one Slig is on the screen (A at 2587 in nine) or in a run, a slide or a
// word (W 1, 50, 100), and nothing is certain of those. The bound allows none of the twelve by the trace alone: a window comes when both are
// off the screen, which the Sligs do each cycle.
TEST(BotOpenPiece, TheTwelveMomentsOfTheLetDownAreRefusedWhereNothingIsCertain)
{
    struct Moment
    {
        s32 mW;
        OpenPiece::Slig mA;
        OpenPiece::Slig mB;
        bool mShot;
    };
    const std::vector<Moment> moments = {
        {1, PieceSlig(2637, true, 8, 220), PieceSlig(2787, false, 5, 30), false},
        {50, PieceSlig(2674, false, 4, 220), PieceSlig(2587, true, 28, 30), false},
        {100, PieceSlig(2655, true, 4, 220), PieceSlig(2734, false, 8, 30), false},
        {150, PieceSlig(2587, false, 0, 220), PieceSlig(2589, true, 8, 30), true},
        {200, PieceSlig(2587, false, 0, 220), PieceSlig(2587, false, 5, 30), true},
        {250, PieceSlig(2587, false, 0, 220), PieceSlig(2587, true, 5, 30), false},
        {300, PieceSlig(2587, false, 0, 220), PieceSlig(2706, false, 2, 30), false},
        {350, PieceSlig(2587, false, 5, 220), PieceSlig(2737, false, 0, 30), false},
        {400, PieceSlig(2587, true, 0, 220), PieceSlig(2645, true, 2, 30), true},
        {450, PieceSlig(2587, true, 0, 220), PieceSlig(2587, true, 0, 30), false},
        {500, PieceSlig(2587, true, 0, 220), PieceSlig(2664, false, 2, 30), false},
        {550, PieceSlig(2587, true, 0, 220), PieceSlig(2737, false, 0, 30), false},
    };
    s32 allowedOfTheNine = 0;
    for (const Moment& m : moments)
    {
        const bool fits = OpenPiece::Fits({m.mA, m.mB}, kMinesScreen, 82);
        if (m.mShot)
        {
            EXPECT_FALSE(fits) << "W " << m.mW;
        }
        else
        {
            allowedOfTheNine += fits ? 1 : 0;
        }
    }
    EXPECT_EQ(allowedOfTheNine, 0);
}

// OpenPiece step 1: the same Sligs with both off the screen and walking away are let go at a window
TEST(BotOpenPiece, PieceFits_LetDownAsBothLeave)
{
    // both off the screen, walking away: A at its far end (a stand of 220), B walking off from just past the edge: the 82 frames and 10 fit
    EXPECT_TRUE(OpenPiece::Fits({PieceSlig(2700, false, 2, 220), PieceSlig(2630, false, 2, 30)}, kMinesScreen, 82));
    // one standing at the far end with 5 frames left: not
    EXPECT_FALSE(OpenPiece::Fits({PieceSlig(2700, false, 2, 220), PieceSlig(2737, false, 0, 30, 5)}, kMinesScreen, 82));
    // one walking at the screen: not
    EXPECT_FALSE(OpenPiece::Fits({PieceSlig(2700, false, 2, 220), PieceSlig(2700, true, 2, 30)}, kMinesScreen, 82));
}

// OpenPiece step 1: the hop way (hop, the run back along the floor, the car) never fits, whatever state the Sligs are in: B is off the screen
// for 100 frames and a bit at the most by its least stand, the way needs 100 or more
TEST(BotOpenPiece, PieceFits_NeverForTheHop)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {});
    const GoToTask::OpenVerdict hop = GoToTask::OpenPieceGo(bot, w.mHop);
    EXPECT_GE(hop.mFrames, 100);
    const GoToTask::OpenVerdict letDown = GoToTask::OpenPieceGo(bot, w.mLetDown);
    EXPECT_LT(letDown.mFrames, hop.mFrames);
    EXPECT_GE(letDown.mFrames, 70);
    EXPECT_LE(letDown.mFrames, 95);
    // every state of B: where it is, either way, standing with any time left, walking
    for (s32 x = 2625; x <= 2737; x += 2)
    {
        for (const bool left : {false, true})
        {
            for (s32 now = -1; now <= 59; now += 4)
            {
                EXPECT_FALSE(OpenPiece::Fits({PieceSlig(x, left, 0, 30, now)}, kMinesScreen, hop.mFrames)) << x << " " << left << " " << now;
                EXPECT_FALSE(OpenPiece::Fits({PieceSlig(x, left, 2, 30, now)}, kMinesScreen, hop.mFrames)) << x << " " << left << " " << now;
            }
        }
    }
}

// OpenPiece step 2: the world's own answer for the let-down (the owner GoToTask::OpenPieceGo, as HopStep and HoistDownStep ask it): both Sligs
// off the screen and away: go; one at its far end with 5 frames left: not
TEST(BotOpenPiece, TheOwnerHoldsTheLetDownUntilBothAreAway)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 30)});
    {
        const GoToTask::OpenVerdict v = GoToTask::OpenPieceGo(bot, w.mLetDown);
        EXPECT_TRUE(v.mGo) << v.mFrames << " open, certain " << v.mCertain << " beam " << v.mBeam;
    }
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2737, false, 0, 30, 5)});
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mGo);
    // a Slig that faces him on the screen holds it, and the hop way is held where the let-down goes
    BotTestAccess::SetSligs(bot, {MinesSligAt(2587, true, 0, 220), MinesSligAt(2737, false, 0, 30, 59)});
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mGo);
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 30)});
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mHop).mGo);
}

// OpenPiece step 2: with the Sligs away, a moving beam that is due on the landing in the frame he comes down holds the piece, and 40 frames
// later it is clear
TEST(BotOpenPiece, PieceFits_BeamOnTheLanding)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 30)});
    BeamAt beam;
    beam.mX1 = 2480;
    beam.mX2 = 2494;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = 2300;
    beam.mMaxX = 2527;
    beam.mVel256 = -1024;
    world.mBeams.push_back(beam);
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mBeam);
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mGo);
    // (the same beam going the other way from the same place: never on him)
    world.mBeams[0].mX1 = 2400;
    world.mBeams[0].mX2 = 2414;
    world.mBeams[0].mVel256 = 1024;
    world.mBeams[0].mMaxX = 3000;
    EXPECT_TRUE(GoToTask::OpenPieceGo(bot, w.mLetDown).mBeam);
    EXPECT_TRUE(GoToTask::OpenPieceGo(bot, w.mLetDown).mGo);
}

// OpenPiece step 2: the way down is chosen by what fits, not by the walk's cost: the hop off the ledge costs less than the let-down, but has
// more frames in the open to the car, so it is the dear one
TEST(BotOpenPiece, WayDown_ByFitNotCost)
{
    MinesWays w;
    BuildMinesWays(w, true);
    World world;
    world.mEntities.push_back(MineCarAt2287());
    world.mSligs = {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 20)};
    const NavEdge& hop = w.mNav.Edges()[static_cast<std::size_t>(w.mHop[0])];
    const NavEdge& letDown = w.mNav.Edges()[static_cast<std::size_t>(w.mLetDown[0])];
    // (and it is not offered at all: its frames in the open are more than the 101 that the floor's Sligs are ever all away)
    EXPECT_LT(BotTestAccess::AeOpenWayCost(w.mNav, world, hop), 0) << "hop lands at " << w.mNav.Nodes()[static_cast<std::size_t>(hop.mTo)].mX;
    EXPECT_EQ(OpenPiece::MostCertain(PieceSlig(2700, false, 2, 20), kMinesScreen), 2 * OpenPiece::Walk(101, false) + 20 + OpenPiece::kTurn);
    EXPECT_EQ(BotTestAccess::AeOpenWayCost(w.mNav, world, letDown), 0);
    // no Slig on that floor: both as they were
    world.mSligs.clear();
    EXPECT_EQ(BotTestAccess::AeOpenWayCost(w.mNav, world, hop), 0);
}

// OpenPiece step 2: no window ever: the step fails with its reason after kNoWindowSteps, never a blind go
TEST(BotOpenPiece, DISABLED_NoWindow_FailsWithReason)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    // a Slig whose beat never leaves the screen: always on it
    BotTestAccess::SetSligs(bot, {MinesSligAt(2587, true, 2, 30)});
    BotTestAccess::FaceLeft(bot, true);
    std::unique_ptr<Task> task = BotTestAccess::GoToCell(bot, 2312, 720);
    ASSERT_NE(task, nullptr);
    bool failed = false;
    std::string why;
    for (s32 i = 0; i < OpenPiece::kNoWindowSteps + 50 && !failed; i++)
    {
        const TaskStep step = task->Next(bot, "");
        failed = step.mKind == TaskStep::Kind::eFailed;
        if (failed)
        {
            why = step.mWhy;
            EXPECT_NE(step.mFlags & FailFlag::kNoWindow, 0u) << "the failure says it is the Sligs' doing, which the action is not given up for";
        }
        else
        {
            EXPECT_FALSE(step.mKind == TaskStep::Kind::ePrim && (step.mPrim.mBits & static_cast<u32>(Btn::eDown)) != 0) << "a blind go at step " << i;
        }
    }
    EXPECT_TRUE(failed);
    EXPECT_NE(why.find("Sligs never away"), std::string::npos) << why;
}

// OpenPiece (18.1): the beam is asked away only from what he cannot break off: the last frames of the hop down till he stands on the landing, then
// each cell of the walk is its own unit that Bot::BeamHolds stops for. FeeCo's depot: hop 1337,340 -> 1362,460, open 67, no Slig, a beam whose round
// is shorter than the piece: with the whole piece asked clear it never went.
TEST(BotOpenPiece, BeamOnlyOnTheDropNoSlig)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    World& world = BotTestAccess::TheWorld(bot);
    const NavEdge& hop = w.mNav.Edges()[static_cast<std::size_t>(w.mHop[0])];
    const s32 landX = w.mNav.Nodes()[static_cast<std::size_t>(hop.mTo)].mX;
    // a beam sweeping to and fro over the walk back, 60 px short of the landing at its nearest, a round of 80 frames
    BeamAt beam;
    beam.mX1 = landX - 120;
    beam.mX2 = landX - 106;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = landX - 150;
    beam.mMaxX = landX - 70;
    beam.mVel256 = 512;
    world.mBeams.push_back(beam);
    BotTestAccess::SetSligs(bot, {});
    const GoToTask::OpenVerdict v = GoToTask::OpenPieceGo(bot, w.mHop);
    EXPECT_FALSE(v.mBeamNever) << "open " << v.mFrames;
    EXPECT_TRUE(v.mBeam);
    EXPECT_TRUE(v.mGo) << "open " << v.mFrames << " certain " << v.mCertain;
}

// OpenPiece (18.1, as measured in the Mines' 64 states): where a Slig is on the floor the whole piece is asked clear of the beam as before; a stop
// in the open for the beam there was seen and woke the alarm. Mines 5, let down 2312,620 to the car: a beam over the walk cell holds it though the drop
// itself is clear; with no Slig the same beam holds nothing (BeamOnlyOnTheDropNoSlig)
TEST(BotOpenPiece, WithASligTheWholePieceIsAskedClearOfTheBeam)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MineCarAt2287());
    BotTestAccess::SetSligs(bot, {MinesSligAt(2700, false, 2, 220), MinesSligAt(2630, false, 2, 30)});
    BeamAt beam;
    beam.mX1 = 2280;
    beam.mX2 = 2294;
    beam.mY1 = 660;
    beam.mY2 = 722;
    beam.mMinX = 1500;
    beam.mMaxX = 3000;
    beam.mVel256 = -1024;
    beam.mPause = 78;
    world.mBeams.push_back(beam);
    const GoToTask::OpenVerdict held = GoToTask::OpenPieceGo(bot, w.mLetDown);
    EXPECT_FALSE(held.mBeam);
    EXPECT_FALSE(held.mGo);
    BotTestAccess::SetSligs(bot, {});
    EXPECT_TRUE(GoToTask::OpenPieceGo(bot, w.mLetDown).mBeam);
}

// OpenPiece (18.2): a Slig whose beat has an end on the screen is back on it as soon as it has turned: no certain window can ever come, known from
// its beat at the first call, not after 4,000 frames. Barracks 1: beat 1662..1912 on a screen that ends at 1875.
TEST(BotOpenPiece, NeverByBeatIsKnownAtOnce)
{
    const OpenPiece::Screen barracks = {1500, 1875};
    OpenPiece::Slig full;
    full.mX = 1700;
    full.mLeftEnd = 1662;
    full.mRightEnd = 1912;
    full.mPauseLeft = 30;
    full.mPauseRight = 30;
    EXPECT_LT(OpenPiece::MostCertain(full, barracks), 67 + OpenPiece::kMargin);
    // a half size one: 9 frames out and 9 back by the edge, with the real most pause it is 72, short of the 77 the piece needs
    OpenPiece::Slig half = full;
    half.mHalf = true;
    half.mPauseLeft = 25;
    half.mPauseRight = 25;
    half.mPauseLeftMax = 54;
    half.mPauseRightMax = 54;
    EXPECT_EQ(OpenPiece::MostCertain(half, barracks), 72);
    // a beat well beyond the screen has room
    OpenPiece::Slig far = full;
    far.mLeftEnd = 1900;
    far.mRightEnd = 2600;
    EXPECT_GE(OpenPiece::MostCertain(far, barracks), 67 + OpenPiece::kMargin);
    // and the owner says it at the first call
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    SligAt s = MinesSligAt(2587, true, 2, 30);
    s.mBeatMin = 2300;
    s.mBeatMax = 2700;
    BotTestAccess::SetSligs(bot, {s});
    const GoToTask::OpenVerdict v = GoToTask::OpenPieceGo(bot, w.mLetDown);
    EXPECT_TRUE(v.mNever) << "most " << v.mMost << " open " << v.mFrames;
    BotTestAccess::SetSligs(bot, {});
    EXPECT_FALSE(GoToTask::OpenPieceGo(bot, w.mLetDown).mNever);
}

// OpenPiece (18.2): where no certain window can exist the older rule of the step decides (the let-down's quiet and its 3,000 frames), the
// piece is not held 4,000 frames and failed
TEST(BotOpenPiece, NeverFallsToTheOlderRule)
{
    MinesWays w;
    BuildMinesWays(w, true);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, MinesFiveInput(), true, 2312, 620);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MineCarAt2287());
    SligAt s = MinesSligAt(2587, true, 2, 30);
    s.mBeatMin = 2300;
    s.mBeatMax = 2700;
    BotTestAccess::SetSligs(bot, {s});
    BotTestAccess::FaceLeft(bot, true);
    std::unique_ptr<Task> task = BotTestAccess::GoToCell(bot, 2312, 720);
    ASSERT_NE(task, nullptr);
    bool down = false;
    for (s32 i = 0; i < 2500 && !down; i++)
    {
        const TaskStep step = task->Next(bot, "");
        ASSERT_NE(step.mKind, TaskStep::Kind::eFailed) << step.mWhy << " at step " << i;
        down = step.mKind == TaskStep::Kind::ePrim && (step.mPrim.mBits & static_cast<u32>(Btn::eDown)) != 0;
    }
    EXPECT_TRUE(down) << "the older rule lets him down after its own count";
}

TEST(Bot, LookGivenUpIsTakenBackAtASaveSomewhereNew)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1800, 1400, 2000, 1400, 0));
    BotTestAccess::Set(bot, in, true, 1987, 1400);
    // not given up: nothing to take back
    EXPECT_FALSE(BotTestAccess::TakeLookBack(bot, 0, 500, 300));
    BotTestAccess::GaveUpLooking(bot, 0, 1612, 1760);
    // a save where it was given up, or a cell of it: still given up
    EXPECT_FALSE(BotTestAccess::TakeLookBack(bot, 0, 1612, 1760));
    EXPECT_TRUE(BotTestAccess::LooksGivenUp(bot, 0));
    // somewhere new, or another path's: back
    EXPECT_FALSE(BotTestAccess::TakeLookBack(bot, 7, 1987, 1400));
    EXPECT_TRUE(BotTestAccess::TakeLookBack(bot, 0, 1987, 1400));
    EXPECT_FALSE(BotTestAccess::LooksGivenUp(bot, 0));
}

TEST(BotLevel, AnErrandNoExitHereLeadsToIsDropped)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature door = Feature(FeatureKind::eDoor, 300, 60, 330, 100);
    door.mDestLevel = 6;
    door.mDestPath = 7;
    in.mFeatures.push_back(door);
    in.mFeatures.push_back(ExpressWell(1, 1, -1));
    NavGraph nav;
    nav.Build(in);
    World world;
    const std::set<s32> none;
    EXPECT_TRUE(BotTestAccess::ErrandOpenHere(nav, world, 7, 6, none, true));
    // the well's off side leads nowhere with its switch always on: no errand to path 1 from here
    EXPECT_FALSE(BotTestAccess::ErrandOpenHere(nav, world, 1, 6, none, true));
    EXPECT_TRUE(BotTestAccess::ErrandOpenHere(nav, world, 1, 6, none, false));
}

TEST(BotLevel, GiveUpTrip_PathOnTheWayKeepsItsMudokons)
{
    // 1 -> 2 -> 3 -> another level, with 7 a dead end off 1
    std::vector<PathSummary> paths(4);
    paths[0].mPath = 1;
    paths[0].mExits = {{5, 2}, {5, 7}};
    paths[1].mPath = 2;
    paths[1].mExits = {{5, 3}};
    paths[2].mPath = 3;
    paths[2].mExits = {{6, 1}};
    paths[3].mPath = 7;
    paths[3].mMudokons = 12;
    paths[3].mExits = {{5, 1}};
    LevelGraph level;
    level.Build(5, paths);
    // entered from 1: 2 is on the way and gone through again, 7 is a dead end
    EXPECT_TRUE(BotTestAccess::TripOnTheWay(level, 2, 1));
    EXPECT_FALSE(BotTestAccess::TripOnTheWay(level, 7, 1));
    // no entry known
    EXPECT_FALSE(BotTestAccess::TripOnTheWay(level, 2, -1));
}

// AO, saving them, Scrabania's path 8: out by its left end into path 7's right end at 7808,1758, which has no way on but back
// ("in reach: 1 regions, 6 of 348 cells"): STUCK there, aosa/by4 and br2. Stuck with no plan in such a pocket just come into,
// the run goes back to the last save of the path it came from, and that path does not go into this one again.
TEST(BotLevel, StuckInAPocketOfAPathJustComeIntoGoesBackAndNotInAgain)
{
    const s32 k8 = 3008;
    const s32 k7 = 3007;
    const std::vector<s32> saves{k7, k8, k8, k7};
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(true, StuckWhy::eNoPlan, true, saves, k7), k8);
    // (not a pocket: more of the path in reach, or something to do in it)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(true, StuckWhy::eNoPlan, false, saves, k7), -1);
    // (stuck for another reason)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(true, StuckWhy::eLevelShut, true, saves, k7), -1);
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(false, StuckWhy::eNoPlan, true, saves, k7), -1);
    // (come in from another level: no path of this one to go back to)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(true, StuckWhy::eNoPlan, true, {4002, k7}, k7), -1);
    // (no save of this visit yet, or none before it)
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(true, StuckWhy::eNoPlan, true, {k7, k8}, k7), -1);
    EXPECT_EQ(::Bot::Bot::DeadEndGoesBack(true, StuckWhy::eNoPlan, true, {k7, k7}, k7), -1);
}

// What a pocket of a path is (Bot::IsPocket): Scrabania's path 7 from path 8's left end, 6 of 348 cells in one region, where he
// came in. Not the Scrabanian Temple's hub (57 of 72) nor its path 6 up on the ledge its portal took him to (30 of 298, away from
// where he came in): those were taken for pockets, and the way into them shut for good, STUCK in the hub (sc9_s1..s4).
TEST(BotLevel, APocketIsOneSmallRegionWhereHeCameIn)
{
    EXPECT_TRUE(::Bot::Bot::IsPocket(1, 6, 348, 7808, 1758, 7808, 1758));
    EXPECT_FALSE(::Bot::Bot::IsPocket(1, 57, 72, 2618, 215, 2618, 216));
    EXPECT_FALSE(::Bot::Bot::IsPocket(1, 30, 298, 1389, 213, 6709, 315));
    EXPECT_FALSE(::Bot::Bot::IsPocket(2, 6, 348, 7808, 1758, 7808, 1758));
}

// AO, grenade errands: an exit that can't be taken from where he is, as things are, is gone round (the next machine is looked for the
// other way, and the way back too), and the nearer one is taken again when it is open. The exit is closed, not the path: from another
// side the same path is still a way.
TEST(BotLevel, AGrenadeErrandGoesRoundAnExitThatCannotBeTakenAndNotThroughAnythingElse)
{
    std::vector<PathSummary> paths(5);
    paths[0].mPath = 1;
    paths[0].mExits = {{3, 2}, {3, 4}};
    paths[1].mPath = 2;
    paths[1].mExits = {{3, 1}, {3, 5}};
    paths[1].mBoomMachines = 1;
    paths[2].mPath = 4;
    paths[2].mExits = {{3, 1}, {3, 3}, {3, 5}};
    paths[3].mPath = 3;
    paths[3].mExits = {{3, 4}};
    paths[3].mBoomMachines = 1;
    paths[4].mPath = 5;
    paths[4].mExits = {{3, 2}, {3, 4}};
    LevelGraph level;
    level.Build(3, paths);
    const ClosedExits none;
    const ClosedExits shut{{1, 2}};
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 1, 5, false, false, {}, none), 2);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 1, 5, false, false, {}, shut), 4);
    // (from the other side, the same path 2 is still a way: only the exit from 1 into it is shut)
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 5, 1, false, false, {}, shut), 2);
    // and back with the grenades: the way round too
    EXPECT_EQ(level.NextHop(1, 5, shut), 4);
    EXPECT_EQ(level.NextHop(1, 5, none), 2);
    // the exit open again: the nearer one
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 1, 5, false, false, {}, none), 2);
    // with the only way round shut too: none
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 1, 5, false, false, {}, ClosedExits{{1, 2}, {1, 4}}), -1);
}

TEST(BotLevel, AGrenadeErrandGoesThroughTheLevelToTheNearestBoomMachineAndBack)
{
    std::vector<PathSummary> paths(6);
    paths[0].mPath = 15;
    paths[0].mExits = {{3, 16}};
    paths[0].mBoomMachines = 2;
    paths[1].mPath = 16;
    paths[1].mExits = {{3, 15}, {3, 18}};
    paths[1].mBoomMachines = 1;
    paths[2].mPath = 18;
    paths[2].mExits = {{3, 16}, {3, 19}, {3, 1}};
    paths[3].mPath = 19;
    paths[3].mExits = {{3, 18}, {3, 20}};
    paths[4].mPath = 20;
    paths[4].mExits = {{3, 19}};
    paths[4].mBoomMachines = 1;
    paths[5].mPath = 1;
    paths[5].mExits = {{3, 18}, {4, 1}};
    LevelGraph level;
    level.Build(3, paths);
    EXPECT_EQ(level.GrenadeHops(16, 18), 3);
    EXPECT_EQ(level.GrenadeHops(16, 15), 1);
    EXPECT_EQ(level.GrenadeHops(18, 19), 2);
    EXPECT_EQ(level.GrenadeHops(19, 18), 2);
    EXPECT_EQ(level.GrenadeHops(16, 18, {20}), -1);
    EXPECT_EQ(level.NearestGrenades(18), 16);
    EXPECT_EQ(level.NearestGrenades(18, {15, 16}), 20);
    EXPECT_EQ(level.NextHop(16, 20), 18);
    EXPECT_EQ(level.NextHop(20, 16), 19);
    EXPECT_EQ(level.NextHop(19, 20), 20);
    EXPECT_EQ(level.NextHop(16, 16), -1);
    const std::map<s32, s32> from16 = ::Bot::Bot::GrenadePaths(level, 16, {15, 18});
    EXPECT_EQ(from16.at(15), 1);
    EXPECT_EQ(from16.at(18), 3);
    // the errand from 16: on with none, a machine of its own left alone in a path gone dry
    const std::set<s32> dry{15, 16};
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 18, 16, false, false, dry), 19);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 19, 16, false, false, dry), 20);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 20, 16, false, true, dry), -1);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 20, 16, true, true, dry), 19);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 19, 16, true, false, dry), 18);
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 18, 16, true, false, dry), 16);
    // (and with none left anywhere: no way on)
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 18, 16, false, false, {15, 16, 20}), -1);
    // where it comes back in: by 18 from 20's (camera 7), by 15 from 15's own (camera 1)
    std::vector<PathSummary> withCams = paths;
    withCams[2].mEntryCameras[16] = {7};
    withCams[0].mEntryCameras[16] = {1};
    LevelGraph cams;
    cams.Build(3, withCams);
    EXPECT_EQ(cams.GrenadesVia(16, 18), 20);
    EXPECT_EQ(cams.GrenadeBackCameras(16, 18), (std::set<s32>{7}));
    EXPECT_EQ(cams.GrenadeBackCameras(16, 15), (std::set<s32>{1}));
    EXPECT_TRUE(cams.GrenadeBackCameras(16, 15, {15}).empty());
    // (nor back into the path it is for after that one's own machine: left out of the plan's, GrenadePaths as from 16)
    EXPECT_EQ(::Bot::Bot::GrenadeErrandHop(level, 18, 16, false, false, {15}), 19);
    EXPECT_EQ(level.NearestGrenades(18, {15}, {16}), 20);
    EXPECT_EQ(level.WithMudokons(), (std::set<s32>{}));
}

// The world view reads what the game had said (its GameSpeak buffer), not what the bot pressed: each word once, with the frame
// it was read at; a restore to an earlier frame lets go of what was read after it, so the list is as on a run that never went on.
TEST(BotEffects, TheWorldReadsTheWordsSaidAndARestoreLetsGoOfLaterOnes)
{
    World world;
    Word events[32] = {};
    for (Word& w : events)
    {
        w = Word::eNone;
    }
    world.NoteSpeech(100, 3, events);
    EXPECT_TRUE(world.mSaid.empty());
    // a look-out pushed at 4, then the game's "nothing" after 60 frames at 5
    events[4] = Word::eSligLookOut;
    world.NoteSpeech(101, 4, events);
    ASSERT_EQ(world.mSaid.size(), 1u);
    EXPECT_EQ(world.mSaid[0].mWord, Word::eSligLookOut);
    EXPECT_EQ(world.mSaid[0].mFrame, 101u);
    world.NoteSpeech(161, 5, events);
    EXPECT_EQ(world.mSaid.size(), 1u);
    EXPECT_TRUE(world.SaidSince(100, Word::eSligLookOut));
    EXPECT_FALSE(world.SaidSince(102, Word::eSligLookOut));
    EXPECT_TRUE(world.SaidSince(100, Word::eNone, Speaker::eSlig));
    EXPECT_FALSE(world.SaidSince(100, Word::eNone, Speaker::eAbe));
    // two in one frame, round the end of the buffer
    events[31] = Word::eHello;
    events[0] = Word::eFollowMe;
    world.mSpeechIndex = 30;
    world.NoteSpeech(170, 0, events);
    ASSERT_EQ(world.mSaid.size(), 3u);
    EXPECT_EQ(world.mSaid[1].mWord, Word::eHello);
    EXPECT_EQ(world.mSaid[2].mWord, Word::eFollowMe);
    // back to frame 120 (a restore): what was read after it is gone, and nothing is taken as said by the jump of the index
    world.NoteSpeech(120, 4, events);
    ASSERT_EQ(world.mSaid.size(), 1u);
    EXPECT_EQ(world.mSaid[0].mFrame, 101u);
    world.NoteSpeech(121, 4, events);
    EXPECT_EQ(world.mSaid.size(), 1u);
}

// Both games' buffers as words, and who says each
TEST(BotEffects, TheGamesWordsAndWhoSaysThem)
{
    EXPECT_EQ(GameView::WordOf(6), Word::eSligLookOut);
    EXPECT_EQ(GameView::WordOf(24), Word::eSligHereBoy);
    EXPECT_EQ(GameView::WordOf(9), Word::eHello);
    EXPECT_EQ(GameView::WordOf(10), Word::eFollowMe);
    EXPECT_EQ(GameView::WordOf(-1), Word::eNone);
    EXPECT_EQ(SpeakerOf(Word::eSligLookOut), Speaker::eSlig);
    EXPECT_EQ(SpeakerOf(Word::eSorry), Speaker::eAbe);
    EXPECT_EQ(SpeakerOf(Word::eGlukkonWhat), Speaker::eGlukkon);
    EXPECT_EQ(SpeakerOf(Word::eOther), Speaker::eNone);
    // the keys: 3 is wait, 4 is anger (AO's by its shoulder button and crouch, Input.cpp). A full run's 34 "anger" failures were all
    // Bot::SpeakWait's key 3, which AO says as wait.
    Word w = Word::eNone;
    EXPECT_TRUE(EffectCheck::KeyWord(Speaker::eAbe, Btn::eSpeak3, w));
    EXPECT_EQ(w, Word::eWait);
    EXPECT_TRUE(EffectCheck::KeyWord(Speaker::eAbe, Btn::eSpeak4, w));
    EXPECT_EQ(w, Word::eAnger);
    // AO's Slig: 3 "get 'im"
    EXPECT_TRUE(EffectCheck::KeyWord(Speaker::eSlig, Btn::eSpeak3, w));
    EXPECT_EQ(w, Word::eSligGetEm);
    EXPECT_TRUE(EffectCheck::KeyWord(Speaker::eSlig, Btn::eSpeak7, w));
    EXPECT_EQ(w, Word::eSligLookOut);
    EXPECT_FALSE(EffectCheck::KeyWord(Speaker::eNone, Btn::eSpeak1, w));
    EXPECT_FALSE(EffectCheck::KeyWord(Speaker::eAbe, Btn::eRun, w));
}

// AO: a Slig taken over says "look out" only with the key held at the end of its speak motion. Held 2 frames and let go,
// nothing is said: that press is a failed effect once its time is up, not a look-out (the Stock Yards' path 2, where
// helpers tuned the shot round a duck that never happened). Held through it, the word comes and the press is met.
TEST(BotEffects, ASpeakKeyLetGoTooSoonIsAFailedEffectAndOneThatSpeaksIsMet)
{
    World world;
    world.mControlled = Speaker::eSlig;
    Word events[32] = {};
    for (Word& w : events)
    {
        w = Word::eNone;
    }
    world.NoteSpeech(1000, 0, events);
    AbeState abe;
    abe.mValid = true;
    abe.mMove = Move::eIdle;
    EffectCheck check;
    std::vector<Expect> failed;
    // two frames held, then nothing: no word in the buffer
    for (u32 f = 1000; f <= 1000 + 2 + EffectCheck::kSayFrames + 1; f++)
    {
        abe.mFrame = f;
        world.NoteSpeech(f, 0, events);
        check.Frame(abe, world, f < 1002 ? static_cast<u32>(Btn::eSpeak7) : 0u, failed);
    }
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eSay);
    EXPECT_EQ(failed[0].mWord, Word::eSligLookOut);
    EXPECT_EQ(failed[0].mSpeaker, Speaker::eSlig);
    EXPECT_EQ(failed[0].mPressed, 1000u);
    EXPECT_EQ(failed[0].mHeld, 1001u);
    EXPECT_EQ(check.mFailed, 1);
    // held again and again (a frame at a time, as a task asks each frame) and the Slig says it at the end of its motion
    failed.clear();
    for (u32 f = 2000; f < 2030; f++)
    {
        abe.mFrame = f;
        if (f == 2012)
        {
            events[1] = Word::eSligLookOut;
        }
        world.NoteSpeech(f, f >= 2012 ? 1 : 0, events);
        check.Frame(abe, world, f < 2011 && f % 2 == 0 ? static_cast<u32>(Btn::eSpeak7) : 0u, failed);
    }
    EXPECT_TRUE(failed.empty());
    EXPECT_EQ(check.mMet, 1);
    EXPECT_TRUE(check.Open().empty());
    // a press undone by a restore (the frame goes back) is not a failure
    abe.mFrame = 3000;
    check.Frame(abe, world, Btn::eSpeak7, failed);
    abe.mFrame = 2500;
    check.Frame(abe, world, 0, failed);
    EXPECT_TRUE(check.Open().empty());
    EXPECT_TRUE(failed.empty());
}

// A lever pull is seen by its switch: action at a lever whose switch stays as it was is a failed effect, one that changes it met
TEST(BotEffects, ALeverPullIsSeenByItsSwitch)
{
    World world;
    world.mControlled = Speaker::eAbe;
    Entity lever;
    lever.mKind = EntityKind::eLever;
    lever.mId = 3004;
    lever.mX1 = 500;
    lever.mX2 = 525;
    lever.mY1 = 80;
    lever.mY2 = 100;
    lever.mSwitch = 12;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    AbeState abe;
    abe.mValid = true;
    abe.mMove = Move::eIdle;
    abe.mX = 490;
    abe.mY = 100;
    abe.mFacingLeft = false;
    ASSERT_NE(EffectCheck::LeverAt(world, abe.mX, abe.mY, false, false), nullptr);
    // facing away from it, two cells off: not at it
    EXPECT_EQ(EffectCheck::LeverAt(world, 440, 100, true, false), nullptr);
    EffectCheck check;
    std::vector<Expect> failed;
    for (u32 f = 10; f < 10 + EffectCheck::kLeverFrames + 3; f++)
    {
        abe.mFrame = f;
        check.Frame(abe, world, f == 10 ? static_cast<u32>(Btn::eAction) : 0u, failed);
    }
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eLever);
    EXPECT_EQ(failed[0].mEntity, 3004u);
    failed.clear();
    for (u32 f = 200; f < 200 + EffectCheck::kLeverFrames + 3; f++)
    {
        abe.mFrame = f;
        world.mSwitches[12] = f >= 220 ? 1 : 0;
        check.Frame(abe, world, f == 200 ? static_cast<u32>(Btn::eAction) : 0u, failed);
    }
    EXPECT_TRUE(failed.empty());
    EXPECT_EQ(check.mMet, 1);
}

// Hellos that the game never had said, three running, fail the task that pressed them, typed (FailWhy::eNoEffect), once: its
// next step is that failure, so what it was for is tried again or planned anew instead of waited for. One or two misses are
// left to the task (it may press again by itself), and one that is said in between starts the count again.
TEST(BotEffects, WordsNotSaidThreeTimesRunningFailTheTaskThatPressedThem)
{
    ::Bot::Bot bot;
    NavInput in;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    BotTestAccess::Set(bot, in, true, 400, 100);
    World& world = BotTestAccess::TheWorld(bot);
    world.mControlled = Speaker::eAbe;
    std::unique_ptr<Task> task = std::make_unique<EffectSayHelloTask>();
    TaskStep step;
    Word events[32] = {};
    for (Word& w : events)
    {
        w = Word::eNone;
    }
    world.NoteSpeech(400, 0, events);
    // a hello every 100 frames (said: the second); the effect counted from frame 500
    s32 index = 0;
    auto run = [&](u32 from, u32 to, bool saySecond)
    {
        for (u32 f = from; f < to; f++)
        {
            if (saySecond && f == 610)
            {
                index = (index + 1) % 32;
                events[index] = Word::eHello;
            }
            world.NoteSpeech(f, index, events);
            BotTestAccess::PressFor(bot, task, f, f % 100 < 3 ? static_cast<u32>(Btn::eSpeak1) : 0u);
        }
    };
    run(500, 800, true);
    // missed at 500 and 700, said at 600 between: one running, no failure
    EXPECT_FALSE(BotTestAccess::TakeEffectFailure(bot, step));
    EXPECT_EQ(bot.Effects().mFailed, 2);
    run(800, 900, false);
    // 700 and 800 missed: two running
    EXPECT_FALSE(BotTestAccess::TakeEffectFailure(bot, step));
    run(900, 900 + 3 + EffectCheck::kSayFrames + 2, false);
    EXPECT_EQ(bot.Effects().mFailed, 4);
    ASSERT_TRUE(BotTestAccess::TakeEffectFailure(bot, step));
    EXPECT_EQ(step.mKind, TaskStep::Kind::eFailed);
    EXPECT_EQ(step.mFail, FailWhy::eNoEffect);
    EXPECT_FALSE(BotTestAccess::TakeEffectFailure(bot, step));
}

// Both games' motions: what Abe goes into
TEST(BotEffects, AbesMotionsSayWhatHeGoesInto)
{
    EXPECT_EQ(GameView::ThroughOf(156), Through::eDoor);
    EXPECT_EQ(GameView::ThroughOf(77), Through::eWell);
    EXPECT_EQ(GameView::ThroughOf(133), Through::eLift);
    // AO: arming or disarming a UXB or a timed mine
    EXPECT_EQ(GameView::ThroughOf(127), Through::eSlap);
    EXPECT_EQ(GameView::ThroughOf(0), Through::eNone);
}

// A throw is seen by what is left in his hand: one fewer, or the throw failed
TEST(BotEffects, AThrowIsSeenByOneFewerInHisHand)
{
    World world;
    world.mRocks = 3;
    AbeState abe = EffectAbe();
    EffectCheck check;
    const auto keys = [](u32 f) { return f < 108 ? static_cast<u32>(Btn::eThrow) : f < 114 ? static_cast<u32>(Btn::eThrow | Btn::eRight) : 0u; };
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 100, 114 + EffectCheck::kThrowFrames + 2, keys, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eThrow);
    EXPECT_EQ(failed[0].mHeld, 113u);
    failed = RunEffects(check, false, world, abe, 300, 400, [](u32 f) { return f < 314 ? static_cast<u32>(Btn::eThrow) : 0u; }, [&](u32 f) { world.mRocks = f >= 312 ? 2 : 3; });
    EXPECT_TRUE(failed.empty());
    EXPECT_EQ(check.mMet, 1);
    // nothing in his hand: no throw to look for
    world.mRocks = 0;
    failed = RunEffects(check, false, world, abe, 500, 600, [](u32 f) { return f < 508 ? static_cast<u32>(Btn::eThrow) : 0u; }, [](u32) {});
    EXPECT_TRUE(failed.empty());
    EXPECT_TRUE(check.Open().empty());
}

// The Slig taken over fires with the throw key: seen by its shoot motion
TEST(BotEffects, ASligsShotIsSeenByItsShootMotion)
{
    World world;
    world.mControlled = Speaker::eSlig;
    SligAt slig;
    slig.mPossessed = true;
    slig.mMotion = 0;
    world.mSligs.push_back(slig);
    AbeState abe = EffectAbe();
    EffectCheck check;
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 10, 10 + EffectCheck::kShootFrames + 3, [](u32 f) { return f == 10 ? static_cast<u32>(Btn::eThrow) : 0u; }, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eShoot);
    failed = RunEffects(check, false, world, abe, 100, 140, [](u32 f) { return f == 100 ? static_cast<u32>(Btn::eThrow) : 0u; },
                        [&](u32 f) { world.mSligs[0].mShooting = f >= 104; world.mSligs[0].mMotion = f >= 104 ? 6 : 0; });
    EXPECT_TRUE(failed.empty());
}

// Action: a rock at his feet is picked up (one more in hand); at nothing a use is looked for (his motion goes into one)
TEST(BotEffects, AnActionIsSeenByWhatItPickedUpOrWentInto)
{
    World world;
    world.mControlled = Speaker::eAbe;
    RockAt rock;
    rock.mX = 410;
    rock.mY = 100;
    world.mRocksDown.push_back(rock);
    AbeState abe = EffectAbe();
    abe.mMove = Move::eCrouch;
    EffectCheck check;
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 10, 10 + EffectCheck::kUseFrames + 3, [](u32 f) { return f == 10 ? static_cast<u32>(Btn::eAction) : 0u; }, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::ePickUp);
    failed = RunEffects(check, false, world, abe, 100, 160, [](u32 f) { return f == 100 ? static_cast<u32>(Btn::eAction) : 0u; }, [&](u32 f) { world.mRocks = f >= 115 ? 1 : 0; });
    EXPECT_TRUE(failed.empty());
    // nothing at his feet, stood: a use (a wheel turned) or nothing
    world.mRocksDown.clear();
    abe.mMove = Move::eIdle;
    failed = RunEffects(check, true, world, abe, 200, 200 + EffectCheck::kUseFrames + 3, [](u32 f) { return f == 200 ? static_cast<u32>(Btn::eAction) : 0u; }, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eUse);
    failed = RunEffects(check, true, world, abe, 300, 360, [](u32 f) { return f == 300 ? static_cast<u32>(Btn::eAction) : 0u; },
                        [&](u32 f) { abe.mThrough = f >= 305 && f < 330 ? Through::eWheel : Through::eNone; });
    EXPECT_TRUE(failed.empty());
}

// Up or down: a door, well, hoist or lift taken, a crouch, or the lift moving; up from standing at nothing is a failed effect
TEST(BotEffects, UpOrDownIsSeenByWhereItTookHim)
{
    World world;
    world.mControlled = Speaker::eAbe;
    AbeState abe = EffectAbe();
    EffectCheck check;
    const auto up = [](u32 f) { return f % 100 < 3 ? static_cast<u32>(Btn::eUp) : 0u; };
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 100, 100 + 3 + EffectCheck::kEnterFrames + 2, up, [](u32) {});
    ASSERT_EQ(failed.size(), 1u);
    EXPECT_EQ(failed[0].mKind, EffectKind::eEnter);
    // into a door
    failed = RunEffects(check, false, world, abe, 200, 260, up, [&](u32 f) { abe.mThrough = f >= 206 ? Through::eDoor : Through::eNone; });
    EXPECT_TRUE(failed.empty());
    abe.mThrough = Through::eNone;
    // down: a crouch
    failed = RunEffects(check, false, world, abe, 300, 360, [](u32 f) { return f == 300 ? static_cast<u32>(Btn::eDown) : 0u; }, [&](u32 f) { abe.mMove = f >= 304 ? Move::eCrouch : Move::eIdle; });
    EXPECT_TRUE(failed.empty());
    // on a lift's rope: it moves him
    abe.mMove = Move::eLiftIdle;
    failed = RunEffects(check, false, world, abe, 400, 460, [](u32 f) { return f == 400 ? static_cast<u32>(Btn::eDown) : 0u; }, [&](u32 f) { abe.mY = f >= 410 ? 110 : 100; });
    EXPECT_TRUE(failed.empty());
    abe.mY = 100;
    failed = RunEffects(check, false, world, abe, 500, 500 + EffectCheck::kEnterFrames + 3, [](u32 f) { return f == 500 ? static_cast<u32>(Btn::eDown) : 0u; }, [](u32) {});
    EXPECT_EQ(failed.size(), 1u);
}

// AO's bells taken over: the chant held lets them go, seen by the pad driving Abe again. A press cut short by his death is no
// failed effect: the death answers for it (the 636 "did not chant" at the bells were all chants as a Scrab killed him).
TEST(BotEffects, AChantInTheBellsIsSeenByAbeBackAndADeathEndsWhatWasOpen)
{
    World world;
    world.mControlled = Speaker::eChimeLock;
    AbeState abe = EffectAbe();
    EffectCheck check;
    std::vector<Expect> failed = RunEffects(check, false, world, abe, 10, 80, [](u32 f) { return f < 45 ? static_cast<u32>(Btn::eChant) : 0u; },
                                            [&](u32 f) { world.mControlled = f >= 41 ? Speaker::eAbe : Speaker::eChimeLock; });
    EXPECT_TRUE(failed.empty());
    EXPECT_EQ(check.mMet, 1);
    // Abe chants, and is killed before he can
    world.mControlled = Speaker::eAbe;
    failed = RunEffects(check, false, world, abe, 100, 200, [](u32 f) { return f < 110 ? static_cast<u32>(Btn::eChant) : 0u; }, [&](u32 f) { abe.mMove = f >= 120 ? Move::eDead : Move::eIdle; });
    EXPECT_TRUE(failed.empty());
    EXPECT_TRUE(check.Open().empty());
}

// FeeCo's path 3 (AE `any`, 15 of 24 starts left): the run of crossings that want him unseen is one go, with no stop to think at the end of each,
// in every profile. Under `any` he stopped after every crossing and the power (95 frames and its fade) ran out before the Sligs of the floor.
TEST(BotUnseen, DISABLED_TheCrossingsThatWantHimUnseenAreOneGoInEveryProfile)
{
    Goap::Action wants;
    wants.mPre.push_back({Key::kInvisNow, 1});
    Goap::Action plain;
    for (const bool saves : {true, false})
    {
        ::Bot::Bot bot;
        NavInput in;
        BotTestAccess::Set(bot, in, saves, 0, 0);
        World& world = BotTestAccess::TheWorld(bot);
        world.mInvisible = true;
        EXPECT_TRUE(BotTestAccess::UnseenRunWanted(bot, wants)) << "saves " << saves;
        EXPECT_FALSE(BotTestAccess::UnseenRunWanted(bot, plain)) << "saves " << saves;
        world.mInvisible = false;
        world.mInvisCharge = true;
        EXPECT_TRUE(BotTestAccess::UnseenRunWanted(bot, wants)) << "saves " << saves;
        world.mInvisCharge = false;
        EXPECT_FALSE(BotTestAccess::UnseenRunWanted(bot, wants)) << "saves " << saves;
    }
}

// How long he is unseen, measured in the game (a tree with GetInvisible in dump_state, FeeCo depot path 3, `invisible out` at frame 0, `invisible in`
// at frame 97 for the 95 frame power of its Ghost Lock, one dump_state a frame): GetInvisible was false on frame 1, true from frame 2, and false again
// on frame 284: one frame to start, the 95 of the power, a frame to notice it is over, the fade back, a frame to clear it.
TEST(BotUnseen, TheFadeBackIsPartOfTheTimeHeIsUnseen)
{
    const s32 power = 95;
    EXPECT_EQ(1 + power + 1 + InvisibleEffect::kFadeBackFrames + 1, 284);
    EXPECT_EQ(InvisibleEffect::kFadeBackFrames, 31 * 6);
}

// AO: a path whose boom machine could not be got to and back is left out of the errand only as long as the switches stand as they did at the
// miss (a miss is a fact of that moment); with one turned it is asked again. No timer, no count.
TEST(BotLevel, APathMissedForGrenadesIsAskedAgainWhenASwitchIsNotAsItWas)
{
    ::Bot::Bot bot;
    EXPECT_TRUE(BotTestAccess::GrenadeDry(bot).empty());
    BotTestAccess::MarkDry(bot, 15);
    EXPECT_EQ(BotTestAccess::GrenadeDry(bot), (std::set<s32>{15}));
    BotTestAccess::SetSwitch(bot, 61, 1);
    EXPECT_TRUE(BotTestAccess::GrenadeDry(bot).empty());
    BotTestAccess::SetSwitch(bot, 61, 0);
    EXPECT_EQ(BotTestAccess::GrenadeDry(bot), (std::set<s32>{15}));
}

// AO, grenade errands: a machine is taken only if the round trip closes. Going through path 15 sets switch 155 for good, which shuts the electric wall
// before path 18's way out into 16 (Rupture Farms return): from 15 the way back into 16 is that wall, so path 15's machine is no use for a debt of
// path 16 while path 20's is, by way of 18 and 19 (c147's route); with no debt in mind the nearer, 15's, is the nearest.
TEST(BotLevel, AGrenadeErrandTakesOnlyAMachineWhoseRoundTripCloses)
{
    std::vector<PathSummary> paths(5);
    paths[0].mPath = 15;
    paths[0].mExits = {{3, 18}};
    paths[0].mBoomMachines = 2;
    paths[0].mSetsForGood = {155};
    paths[1].mPath = 16;
    paths[1].mExits = {{3, 15}, {3, 18}};
    paths[2].mPath = 18;
    paths[2].mExits = {{3, 16}, {3, 19}, {3, 15}};
    PathSummary::Guard wall;
    wall.mLevel = 3;
    wall.mPath = 16;
    wall.mSwitch = 155;
    wall.mShutValue = 1;
    paths[2].mGuards = {wall};
    paths[3].mPath = 19;
    paths[3].mExits = {{3, 18}, {3, 20}};
    paths[4].mPath = 20;
    paths[4].mExits = {{3, 19}};
    paths[4].mBoomMachines = 3;
    LevelGraph level;
    level.Build(3, paths);
    EXPECT_EQ(level.NearestGrenades(16, {}, {16}, {}, -1), 15);
    EXPECT_EQ(level.NearestGrenades(16, {}, {16}, {}, 16), 20);
    // (15 itself gives a way back into 16 on the map, a direct exit: it is not gone through for the debt because going through it shuts the other way back)
    level = LevelGraph();
    paths[0].mExits = {{3, 18}, {3, 16}};
    level.Build(3, paths);
    EXPECT_EQ(level.NearestGrenades(16, {}, {16}, {}, 16), 20);
    EXPECT_EQ(level.NearestGrenades(16, {}, {16}, {}, -1), 15);
    EXPECT_TRUE(level.ShutsAWayInto(15, 16));
    EXPECT_FALSE(level.ShutsAWayInto(18, 16));
    EXPECT_TRUE(level.ShutBy({16, 18, 19, 20}).empty());
    EXPECT_EQ(level.ShutBy({16, 15}), (ClosedExits{{18, 16}}));
}
