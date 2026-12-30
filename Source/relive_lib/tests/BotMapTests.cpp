#include "BotTestsShared.hpp"
#include "Bot/World/MoveProbe.hpp"
#include "Bot/World/MovesTable.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/Moves/Line.hpp"
#include "Bot/Planner/Prices.hpp"
#include "../AliveLibAE/FootSwitch.hpp"
#include "Collisions.hpp"
#include "ResourceManager.hpp"
#include <algorithm>

// What the map takes from the game's own code and from the moves the game made (Bot/World), without a game running

static NavInput AFloorWithATeleporter(s32 plateX1, s32 plateX2)
{
    NavInput in;
    in.mCamW = 375;
    in.mCamH = 260;
    in.mGrid = {12, 362, 6, 370, 12, 6, 0, 375, 0, 260, 375, 260}; // (Exoddus' screens lie side by side)
    in.mLines = {Line(250, 260, 620, 260, 0), Line(250, 60, 400, 60, 0)};
    NavFeature from = Feature(FeatureKind::eTeleporter, 480, 200, 550, 264);
    from.mA = 3;
    from.mB = 4;
    from.mSwitch = 185;
    NavFeature to = Feature(FeatureKind::eTeleporter, 310, 20, 340, 64);
    to.mA = 4;
    from.mDestCamera = to.mCamera;
    NavFeature plate = Feature(FeatureKind::ePlate, plateX1, 250, plateX2, 264);
    plate.mSwitch = from.mSwitch;
    in.mFeatures = {from, to, plate};
    return in;
}

static std::vector<s32> CellsThatTeleport(const NavGraph& map)
{
    std::vector<s32> at;
    for (const NavEdge& edge : map.Edges())
    {
        if (edge.mKind == EdgeKind::eTeleport)
        {
            at.push_back(map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mX);
        }
    }
    return at;
}

// A plate is stood on only strictly inside its box (the Mudanchee vault's ender: he waited at 1222 beside one that ends at 1220)
TEST(BotMap, APlateIsStoodOnOnlyInsideItsBox)
{
    NavGraph map;
    map.Build(AFloorWithATeleporter(0, 0));
    std::vector<s32> cells;
    for (const NavNode& n : map.Nodes())
    {
        if (n.mY == 260 && n.mX > 485 && n.mX < 545)
        {
            cells.push_back(n.mX);
        }
    }
    ASSERT_GE(cells.size(), 2u);
    NavGraph between;
    between.Build(AFloorWithATeleporter(cells[0], cells[1]));
    EXPECT_TRUE(CellsThatTeleport(between).empty()); // (at either end of it he is not on it)
    NavGraph wider;
    wider.Build(AFloorWithATeleporter(cells[0] - 1, cells[1]));
    EXPECT_EQ(CellsThatTeleport(wider), std::vector<s32>{cells[0]});
}

// A gate that he opens as he walks over the plate before it wants no switch first: only where the plate lies on the floor he comes along
TEST(BotMap, AGateBehindAPlateOpensByItself)
{
    for (const s32 floorOfThePlate : {260, 160})
    {
        NavInput in = AFloorWithATeleporter(0, 0);
        NavFeature gate = Feature(FeatureKind::eBarrier, 495, 200, 505, 260);
        gate.mSwitch = 9;
        gate.mStartClosed = true;
        gate.mSolid = true;
        NavFeature plate = Feature(FeatureKind::ePlate, 425, floorOfThePlate - 10, 449, floorOfThePlate);
        plate.mSwitch = 9;
        in.mFeatures = {gate, plate};
        NavGraph map;
        map.Build(in);
        const auto through = std::find_if(map.Edges().begin(), map.Edges().end(), [&map](const NavEdge& e) {
            return e.mKind == EdgeKind::eWalk && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mX < 500 && map.Nodes()[static_cast<std::size_t>(e.mTo)].mX >= 500;
        });
        ASSERT_NE(through, map.Edges().end());
        s32 switchId = 0;
        s32 value = 0;
        EXPECT_EQ(map.Condition(*through, &switchId, &value), floorOfThePlate != 260);
    }
}

// A plate that turns the gate's switch the other way each time he steps on it (Bonewerkz, the plate before the Slogs' door): to who comes over the plate the gate is
// open while it is shut, for he opens it, and shut while it is open, for he shuts it in his own face. Who stands on the plate, or between it and the gate, steps
// on it no more: to him the gate is as its switch says
TEST(BotMap, AGateBehindAPlateThatTurnsItsSwitchIsOpenToWhoComesWhileItIsShut)
{
    NavInput in = AFloorWithATeleporter(0, 0);
    NavFeature gate = Feature(FeatureKind::eBarrier, 495, 200, 505, 260);
    gate.mSwitch = 9;
    gate.mStartClosed = true;
    gate.mSolid = true;
    NavFeature plate = Feature(FeatureKind::ePlate, 425, 250, 449, 260);
    plate.mSwitch = 9;
    plate.mA = 2;
    in.mFeatures = {gate, plate};
    NavGraph map;
    map.Build(in);
    const auto through = std::find_if(map.Edges().begin(), map.Edges().end(), [&map](const NavEdge& e) {
        return e.mKind == EdgeKind::eWalk && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mX < 500 && map.Nodes()[static_cast<std::size_t>(e.mTo)].mX >= 500;
    });
    ASSERT_NE(through, map.Edges().end());
    s32 switchId = 0;
    s32 value = -1;
    ASSERT_TRUE(map.Condition(*through, &switchId, &value));
    EXPECT_EQ(switchId, 9);
    EXPECT_EQ(value, 0);
    EXPECT_EQ(map.TurnsBefore(*through, nullptr), 1);
    const BotCore::Cell before = map.NodeAt(300, 260, false);
    const BotCore::Cell on = map.NodeAt(437, 260, false);
    const BotCore::Cell between = map.NodeAt(470, 260, false);
    const BotCore::Cell beyond = map.NodeAt(590, 260, false);
    ASSERT_TRUE(before >= 0 && on >= 0 && between >= 0 && beyond >= 0);
    for (const s32 open : {0, 1})
    {
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::SwitchIs(9, open));
        view.PretendAt(BotCore::Who::Abe(), before);
        EXPECT_EQ(view.GateIsShut(*through), open == 1);
        EXPECT_EQ(view.WayEdges(before, beyond, true).empty(), open == 1);
        for (const BotCore::Cell past : {on, between})
        {
            view.PretendAt(BotCore::Who::Abe(), past);
            EXPECT_EQ(view.GateIsShut(*through), open == 0);
            EXPECT_EQ(view.WayEdges(past, beyond, true).empty(), open == 0);
        }
    }
}

// Two such plates before the gate, one on each side of a lock (Mudomo, vault 2): who runs over both finds it as it was, who stands on the first or between them has one before him
TEST(BotMap, AGateBehindTwoPlatesThatTurnItsSwitchIsAsItWas)
{
    NavInput in = AFloorWithATeleporter(0, 0);
    NavFeature gate = Feature(FeatureKind::eBarrier, 495, 200, 505, 260);
    gate.mSwitch = 9;
    gate.mStartClosed = true;
    gate.mSolid = true;
    NavFeature near = Feature(FeatureKind::ePlate, 450, 250, 474, 260);
    near.mSwitch = 9;
    near.mA = 2;
    NavFeature far = Feature(FeatureKind::ePlate, 400, 250, 424, 260);
    far.mSwitch = 9;
    far.mA = 2;
    in.mFeatures = {gate, near, far};
    NavGraph map;
    map.Build(in);
    const auto through = std::find_if(map.Edges().begin(), map.Edges().end(), [&map](const NavEdge& e) {
        return e.mKind == EdgeKind::eWalk && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mX < 500 && map.Nodes()[static_cast<std::size_t>(e.mTo)].mX >= 500;
    });
    ASSERT_NE(through, map.Edges().end());
    EXPECT_EQ(map.TurnsBefore(*through, nullptr), 2);
    s32 switchId = 0;
    s32 value = -1;
    ASSERT_TRUE(map.Condition(*through, &switchId, &value));
    EXPECT_EQ(value, 1);
    // (where he stands, and whether the gate is then shut to him while its switch is on)
    const std::pair<s32, bool> places[] = {{300, false}, {412, true}, {437, true}, {462, false}};
    for (const auto& place : places)
    {
        const BotCore::Cell at = map.NodeAt(place.first, 260, false);
        ASSERT_GE(at, 0);
        for (const s32 on : {0, 1})
        {
            BotCore::WorldView view(map);
            view.SetTrue(BotCore::SwitchIs(9, on));
            view.PretendAt(BotCore::Who::Abe(), at);
            EXPECT_EQ(view.GateIsShut(*through), (on == 1) == place.second) << place.first << " switch " << on;
        }
    }
}

// The box a plate is stood on in is its picture's, not the level's rectangle, and the plate's own test is strict
TEST(BotMap, APlatesBoxIsItsPictures)
{
    PerFrameInfo frame;
    frame.mBoundMin = {-16, -10};
    frame.mBoundMax = {15, 9};
    const PSX_RECT half = BaseAnimatedWithPhysicsGameObject::BoundingRectAt(frame, FP_FromInteger(1212), FP_FromInteger(820), FP_FromDouble(0.5));
    EXPECT_EQ(half.x, 1204);
    EXPECT_EQ(half.w, 1219);
    const PSX_RECT flipped = BaseAnimatedWithPhysicsGameObject::BoundingRectAt(frame, FP_FromInteger(1212), FP_FromInteger(820), FP_FromInteger(1), true);
    EXPECT_EQ(flipped.x, 1212 - 15);
    EXPECT_EQ(flipped.w, 1212 + 16);
    const PSX_RECT his = {1200, 780, 1230, 820};
    EXPECT_FALSE(::FootSwitch::IsOn(half, 1204, his));
    EXPECT_TRUE(::FootSwitch::IsOn(half, 1205, his));
    EXPECT_FALSE(::FootSwitch::IsOn(half, 1219, his));
    EXPECT_FALSE(::FootSwitch::IsOn(half, 1210, {1200, 700, 1230, 740})); // (on a floor above it)
}

// A line of the table is every move that ends alike: from each of its cells, seen from where he stands
TEST(BotMap, ATableOfMovesIsReadAsItIsWritten)
{
    std::vector<MadeMove> moves;
    std::string error;
    ASSERT_TRUE(MovesTable::Parse("rrf 216 25 s 175 -1 f 49 : 265*3 400\nhlb 100 0 d : 300\nolf 216 0 u : 240\n", moves, error)) << error;
    ASSERT_EQ(moves.size(), 6u);
    EXPECT_EQ(moves[1].mKind, MadeMove::Kind::eRunJump);
    EXPECT_FALSE(moves[1].mLeft);
    EXPECT_EQ(moves[1].mX, 290);
    EXPECT_EQ(moves[1].mTakeOff, 315);
    EXPECT_EQ(moves[1].mToX, 465);
    EXPECT_EQ(moves[1].mToY, 215);
    EXPECT_EQ(moves[1].mTurns, 49);
    EXPECT_EQ(moves[3].mX, 400);
    EXPECT_EQ(moves[4].mEnd, MadeMove::End::eDies);
    EXPECT_TRUE(moves[4].mHalf);
    EXPECT_FALSE(moves[4].Lands());
    EXPECT_EQ(moves[5].mEnd, MadeMove::End::eNotSeen);
    EXPECT_FALSE(MovesTable::Parse("hop right 240,216\n", moves, error));
}

// The table is in the program. A path that is not the one it was made on is told from one that has none
TEST(BotMap, TheMovesOfAnotherPathAreNotTaken)
{
    std::vector<MadeMove> moves;
    EXPECT_EQ(MovesTable::Of("rupture_farms/15", "0", moves), MovesTable::Found::eOtherData);
    EXPECT_EQ(MovesTable::Of("rupture_farms/1", "0", moves), MovesTable::Found::eNotMeasured);
    EXPECT_TRUE(moves.empty());
}

// The ender of a level is a level of its own, but its paths were measured with the level's: told by the number and by what lies in the path
TEST(BotMap, APathIsKnownByWhatLiesInItNotByTheNameOfItsLevel)
{
    const GameType before = GetGameType();
    SetGameType(GameType::eAe);
    std::vector<MadeMove> level;
    std::vector<MadeMove> ender;
    EXPECT_EQ(MovesTable::Of("bonewerkz/14", "c65c200ffd4e125b", level), MovesTable::Found::eMeasured);
    EXPECT_EQ(MovesTable::Of("bonewerkz_ender/14", "c65c200ffd4e125b", ender), MovesTable::Found::eMeasured);
    EXPECT_FALSE(ender.empty());
    EXPECT_EQ(ender.size(), level.size());
    EXPECT_EQ(MovesTable::Of("bonewerkz_ender/14", "0", ender), MovesTable::Found::eNotMeasured);
    SetGameType(before);
}

static NavInput AFloorOverAnother()
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 160, 400, 160, 0), Line(250, 260, 610, 260, 0)};
    return in;
}

static std::vector<NavEdge> FallsOff(const NavGraph& map)
{
    std::vector<NavEdge> falls;
    std::copy_if(map.Edges().begin(), map.Edges().end(), std::back_inserter(falls), [&map](const NavEdge& e) { return e.mKind == EdgeKind::eFall && !e.mLeft && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mY == 160; });
    return falls;
}

// The map reckons a fall off a floor's end. What came of it in the game stands in its place: the same move to where he came down, at the turns it took, or none
TEST(BotMap, WhatTheGameMadeStandsInThePlaceOfWhatIsReckoned)
{
    NavGraph reckoned;
    reckoned.Build(AFloorOverAnother());
    ASSERT_EQ(FallsOff(reckoned).size(), 1u);
    const NavNode& from = reckoned.Nodes()[static_cast<std::size_t>(FallsOff(reckoned)[0].mFrom)];
    const s32 farther = reckoned.Nodes()[static_cast<std::size_t>(FallsOff(reckoned)[0].mTo)].mX + 2 * NavGraph::GridStep(false);
    for (const MadeMove::End end : {MadeMove::End::eStands, MadeMove::End::eDies, MadeMove::End::eNotSeen})
    {
        NavInput in = AFloorOverAnother();
        MadeMove move;
        move.mKind = MadeMove::Kind::eStepOff;
        move.mEnd = end;
        move.mX = from.mX;
        move.mY = from.mY;
        move.mToX = farther;
        move.mToY = 260;
        move.mTurns = 47;
        in.mMeasured = true;
        in.mMade = {move};
        NavGraph map;
        map.Build(in);
        const std::vector<NavEdge> falls = FallsOff(map);
        ASSERT_EQ(falls.size(), end == MadeMove::End::eDies ? 0u : 1u);
        if (end == MadeMove::End::eStands)
        {
            EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(falls[0].mTo)].mX, farther);
            EXPECT_EQ(falls[0].mCost, move.mTurns);
        }
        if (end == MadeMove::End::eNotSeen)
        {
            EXPECT_EQ(falls[0].mTo, FallsOff(reckoned)[0].mTo);
        }
    }
    // (he came down where the map has no cell: what it reckons stays)
    NavInput in = AFloorOverAnother();
    MadeMove move;
    move.mKind = MadeMove::Kind::eStepOff;
    move.mX = from.mX;
    move.mY = from.mY;
    move.mToX = farther;
    move.mToY = 220;
    in.mMeasured = true;
    in.mMade = {move};
    NavGraph map;
    map.Build(in);
    EXPECT_EQ(FallsOff(map).size(), 1u);
}

// Of several run-ups from one cell to another the quickest is the way, and one over a mine wants the mine gone first
TEST(BotMap, TheRunUpOfAMadeJumpIsTheQuickestAndSeesTheMines)
{
    NavInput in = AFloorOverAnother();
    in.mLines.push_back(Line(1300, 40, 1600, 40, 0)); // (on another screen and far above: no jump the map reckons goes there)
    NavFeature mine = Feature(FeatureKind::eHazard, 495, 240, 505, 262);
    mine.mSwitch = 77;
    in.mFeatures = {mine};
    NavGraph plain;
    plain.Build(in);
    MadeMove move;
    move.mKind = MadeMove::Kind::eRunJump;
    move.mX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(465, 260, false))].mX;
    move.mY = 260;
    move.mToX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(1400, 40, false))].mX;
    move.mToY = 40;
    move.mTakeOff = move.mX + 25;
    move.mTurns = 60;
    MadeMove longer = move;
    longer.mTakeOff = move.mX + 75;
    longer.mTurns = 58;
    in.mMeasured = true;
    in.mMade = {move, longer};
    NavGraph map;
    map.Build(in);
    std::vector<NavEdge> jumps;
    std::copy_if(map.Edges().begin(), map.Edges().end(), std::back_inserter(jumps), [&map](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && map.Nodes()[static_cast<std::size_t>(e.mTo)].mY == 40; });
    ASSERT_EQ(jumps.size(), 1u);
    EXPECT_EQ(jumps[0].mX, longer.mTakeOff);
    EXPECT_EQ(jumps[0].mClear, 0);
}

// Two run-ups from one cell to another, the quicker with its take-off on a mine: the way is the one that leaves the mine alone, whichever the table names first
TEST(BotMap, ARunUpOverAMineIsNotTakenForOneThatIsFree)
{
    for (const bool quickerFirst : {false, true})
    {
        NavInput in = AFloorOverAnother();
        in.mLines.push_back(Line(1300, 40, 1600, 40, 0));
        NavFeature mine = Feature(FeatureKind::eHazard, 508, 240, 520, 262);
        mine.mSwitch = 77;
        in.mFeatures = {mine};
        NavGraph plain;
        plain.Build(in);
        MadeMove before;
        before.mKind = MadeMove::Kind::eRunJump;
        before.mX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(465, 260, false))].mX;
        before.mY = 260;
        before.mToX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(1400, 40, false))].mX;
        before.mToY = 40;
        before.mTakeOff = before.mX + 25;
        before.mTurns = 51;
        MadeMove onIt = before;
        onIt.mTakeOff = before.mX + 50;
        onIt.mTurns = 49;
        ASSERT_TRUE(plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(onIt.mTakeOff, 260, false))].mHazard);
        ASSERT_FALSE(plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(before.mTakeOff, 260, false))].mHazard);
        in.mMeasured = true;
        in.mMade = quickerFirst ? std::vector<MadeMove>{onIt, before} : std::vector<MadeMove>{before, onIt};
        NavGraph map;
        map.Build(in);
        std::vector<NavEdge> jumps;
        std::copy_if(map.Edges().begin(), map.Edges().end(), std::back_inserter(jumps), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mMeasured; });
        ASSERT_EQ(jumps.size(), 1u);
        EXPECT_EQ(jumps[0].mX, before.mTakeOff);
        EXPECT_EQ(jumps[0].mClear, -1);
    }
}

// Over a gap the running jump takes him fewer turns than the walk to its edge and the hop. Who walks takes the hop all the same: a running jump is no walk
TEST(BotMap, WhoWalksHopsOverTheGapThatWhoRunsJumps)
{
    NavInput in = AFloorOverAnother();
    in.mLines = {Line(250, 260, 400, 260, 0), Line(490, 260, 700, 260, 0)};
    NavGraph plain;
    plain.Build(in);
    const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
    MadeMove hop;
    hop.mX = x(390);
    hop.mY = 260;
    hop.mToX = x(500);
    hop.mToY = 260;
    hop.mTurns = 43;
    MadeMove jump = hop;
    jump.mKind = MadeMove::Kind::eRunJump;
    jump.mX = x(315);
    jump.mTakeOff = x(390);
    jump.mToX = x(550);
    jump.mTurns = 49;
    in.mMeasured = true;
    in.mMade = {hop, jump};
    NavGraph map;
    map.Build(in);
    const BotCore::WorldView view(map);
    for (const bool byRun : {false, true})
    {
        std::vector<EdgeKind> kinds;
        for (const s32 edge : view.WayEdges(map.NodeAt(jump.mX, 260, false), map.NodeAt(jump.mToX, 260, false), byRun))
        {
            kinds.push_back(map.Edges()[static_cast<std::size_t>(edge)].mKind);
        }
        EXPECT_EQ(std::count(kinds.begin(), kinds.end(), EdgeKind::eRunJump), byRun ? 1 : 0);
        EXPECT_EQ(std::count(kinds.begin(), kinds.end(), EdgeKind::eHop), byRun ? 0 : 1);
    }
    // (where nothing was measured the map's own price of the jump stands, whoever goes)
    NavGraph reckoned;
    in.mMeasured = false;
    reckoned.Build(in);
    const auto jumps = std::find_if(reckoned.Edges().begin(), reckoned.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump; });
    ASSERT_NE(jumps, reckoned.Edges().end());
    EXPECT_EQ(BotCore::Prices::Of(reckoned, *jumps, false), jumps->mCost);
}

// The game timed each from a stand. A hop that is a few turns quicker than the jump at a run is the quicker way for one who stands, and not for one who comes running: he has to stop first
TEST(BotMap, OneWhoRunsPaysForTheStopBeforeAMeasuredHop)
{
    NavInput in = AFloorOverAnother();
    in.mLines = {Line(250, 260, 400, 260, 0), Line(490, 260, 700, 260, 0)};
    NavGraph plain;
    plain.Build(in);
    const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
    MadeMove hop;
    hop.mX = x(390);
    hop.mY = 260;
    hop.mToX = x(500);
    hop.mToY = 260;
    hop.mTurns = 44;
    MadeMove jump = hop;
    jump.mKind = MadeMove::Kind::eRunJump;
    jump.mX = x(315);
    jump.mTakeOff = hop.mX;
    in.mMeasured = true;
    in.mMade = {hop};
    NavGraph hops;
    hops.Build(in);
    const BotCore::WorldView byHop(hops);
    const s32 from = hops.NodeAt(jump.mX, 260, false);
    const s32 to = hops.NodeAt(hop.mToX, 260, false);
    s32 turns = 0;
    for (const s32 edge : byHop.WayEdges(from, to, true))
    {
        turns += hops.Edges()[static_cast<std::size_t>(edge)].mCost;
    }
    ASSERT_GT(turns, hop.mTurns);
    jump.mTurns = turns + 2;
    in.mMade = {hop, jump};
    NavGraph map;
    map.Build(in);
    const std::vector<s32> way = BotCore::WorldView(map).WayEdges(map.NodeAt(jump.mX, 260, false), map.NodeAt(hop.mToX, 260, false), true);
    ASSERT_FALSE(way.empty());
    EXPECT_EQ(map.Edges()[static_cast<std::size_t>(way.back())].mKind, EdgeKind::eRunJump); // (from where he comes to at a run: the run-up may be shorter)
}

// A run-up of one cell carries him somewhere else than a full one: he may come running from farther off, so that is no way. One that ends where a full one does is
TEST(BotMap, AShortRunUpIsAWayOnlyWhereAFullRunEndsTheSame)
{
    for (const s32 off : {0, 50})
    {
        NavInput in = AFloorOverAnother();
        in.mLines.push_back(Line(1300, 40, 1600, 40, 0));
        NavGraph plain;
        plain.Build(in);
        const auto x = [&plain](s32 at, s32 y) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, y, false))].mX; };
        MadeMove shorter;
        shorter.mKind = MadeMove::Kind::eRunJump;
        shorter.mTakeOff = x(490, 260);
        shorter.mX = shorter.mTakeOff - 25;
        shorter.mY = 260;
        shorter.mToX = x(1400, 40);
        shorter.mToY = 40;
        shorter.mTurns = 50;
        MadeMove full = shorter;
        full.mX = shorter.mTakeOff - 75;
        full.mToX += off;
        full.mTurns = 58;
        in.mMeasured = true;
        in.mMade = {shorter, full};
        NavGraph map;
        map.Build(in);
        const auto jumps = std::count_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mX2 == 0; });
        const auto shorts = std::count_if(map.Edges().begin(), map.Edges().end(), [&](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mX == shorter.mX; });
        EXPECT_EQ(shorts, off == 0 ? 1 : 0);
        EXPECT_GE(jumps, 1);
    }
}

// The probe had him run up from behind a shut gate: he stayed where he was. That is no run to that take-off, and the jump from this side of the gate is the way it was made (the ender of
// Mudanchee's vaults, path 10: the only way off a ledge the Fleeches wake at was thrown out for it)
TEST(BotMap, ARunThatNeverSetOffSaysNothingOfTheJump)
{
    for (const bool stayed : {true, false})
    {
        NavInput in = AFloorOverAnother();
        in.mLines.push_back(Line(1300, 40, 1600, 40, 0));
        NavGraph plain;
        plain.Build(in);
        const auto x = [&plain](s32 at, s32 y) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, y, false))].mX; };
        MadeMove jump;
        jump.mKind = MadeMove::Kind::eRunJump;
        jump.mTakeOff = x(490, 260);
        jump.mX = jump.mTakeOff - 25;
        jump.mY = 260;
        jump.mToX = x(1400, 40);
        jump.mToY = 40;
        jump.mTurns = 50;
        MadeMove behind = jump;
        behind.mX = jump.mTakeOff - 75;
        behind.mToX = stayed ? behind.mX : behind.mX + 25;
        behind.mToY = 260;
        behind.mTurns = 223;
        in.mMeasured = true;
        in.mMade = {jump, behind};
        NavGraph map;
        map.Build(in);
        const auto isIt = [&](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && map.Nodes()[static_cast<std::size_t>(e.mFrom)].mX == jump.mX && map.Nodes()[static_cast<std::size_t>(e.mTo)].mX == jump.mToX; };
        EXPECT_EQ(std::any_of(map.Edges().begin(), map.Edges().end(), isIt), stayed);
    }
}

// The probe stood him up in a tunnel and had him run out of it. He rolls there: his full run is the longest from where he can stand (the Board Room's path 6, from the
// mouth of each tunnel over three mines). With no ceiling there the longer run is the full one
TEST(BotMap, ARunUpFromUnderALowCeilingIsNoFullRun)
{
    for (const bool low : {false, true})
    {
        NavInput in = AFloorOverAnother();
        in.mLines.push_back(Line(1300, 40, 1600, 40, 0));
        NavGraph plain;
        plain.Build(in);
        const auto x = [&plain](s32 at, s32 y) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, y, false))].mX; };
        MadeMove mouth;
        mouth.mKind = MadeMove::Kind::eRunJump;
        mouth.mTakeOff = x(490, 260);
        mouth.mX = mouth.mTakeOff - 25;
        mouth.mY = 260;
        mouth.mToX = x(1400, 40);
        mouth.mToY = 40;
        mouth.mTurns = 56;
        MadeMove inside = mouth;
        inside.mX = mouth.mTakeOff - 75;
        inside.mToX += 25;
        inside.mTurns = 149;
        in.mMeasured = true;
        in.mMade = {mouth, inside};
        if (low)
        {
            in.mLines.push_back(Line(inside.mX - 30, 220, mouth.mX - 20, 220, static_cast<s32>(eLineTypes::eCeiling_3)));
        }
        NavGraph map;
        map.Build(in);
        ASSERT_EQ(map.Nodes()[static_cast<std::size_t>(map.NodeAt(inside.mX, 260, false))].mLow, low);
        ASSERT_FALSE(map.Nodes()[static_cast<std::size_t>(map.NodeAt(mouth.mX, 260, false))].mLow);
        std::vector<NavEdge> jumps;
        std::copy_if(map.Edges().begin(), map.Edges().end(), std::back_inserter(jumps), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mMeasured && e.mX2 == 0; });
        ASSERT_EQ(jumps.size(), 1u) << low;
        const MadeMove& his = low ? mouth : inside;
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(jumps[0].mFrom)].mX, his.mX);
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(jumps[0].mTo)].mX, his.mToX);
        EXPECT_EQ(jumps[0].mCost, his.mTurns);
    }
}

// Out of a tunnel he was seen to run on along the floor with no landing: no edge, and what the map reckons of that jump goes too, for it was not made
TEST(BotMap, NoRunningJumpBeginsUnderALowCeiling)
{
    for (const bool low : {false, true})
    {
        NavInput in = AFloorOverAnother();
        in.mLines.push_back(Line(1300, 40, 1600, 40, 0));
        NavGraph plain;
        plain.Build(in);
        MadeMove run;
        run.mKind = MadeMove::Kind::eRunJump;
        run.mX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(440, 260, false))].mX;
        run.mY = 260;
        run.mTakeOff = run.mX + 25;
        run.mToX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(1400, 40, false))].mX;
        run.mToY = 40;
        run.mTurns = 53;
        in.mMeasured = true;
        in.mMade = {run};
        if (low)
        {
            in.mLines.push_back(Line(run.mX - 30, 220, run.mX + 5, 220, static_cast<s32>(eLineTypes::eCeiling_3)));
        }
        NavGraph map;
        map.Build(in);
        const auto jumps = std::count_if(map.Edges().begin(), map.Edges().end(), [&run](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mX == run.mTakeOff; });
        EXPECT_EQ(jumps, low ? 0 : 1);
    }
}

// Oddysee's screens lie apart and the gap between them is skipped: a run-up begins on the screen before as it does in play (the Paramonian Temple's path 1, a
// jump at 3337 with the floor of its own screen from 3312 on: run at from farther off he takes off a cell later, and falls to his death)
TEST(BotMap, ARunUpBeginsOnTheScreenBefore)
{
    NavInput in = AFloorOverAnother();
    in.mLines = {Line(250, 260, 1700, 260, 0)};
    NavGraph map;
    map.Build(in);
    const auto across = std::find_if(map.Edges().begin(), map.Edges().end(), [&map](const NavEdge& e) {
        return e.mKind == EdgeKind::eWalk && map.Nodes()[static_cast<std::size_t>(e.mTo)].mX - map.Nodes()[static_cast<std::size_t>(e.mFrom)].mX > 3 * NavGraph::GridStep(false);
    });
    ASSERT_NE(across, map.Edges().end());
    EXPECT_EQ(MoveProbe::CellsBack(map, across->mTo, false, 1), across->mFrom);
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(MoveProbe::CellsBack(map, across->mTo, false, 3))].mX, map.Nodes()[static_cast<std::size_t>(across->mFrom)].mX - 50);
    EXPECT_EQ(MoveProbe::CellsBack(map, map.NodeAt(265, 260, false), false, 3), -1);
}

static MadeMove Made(MadeMove::Kind kind, bool left, s32 x, s32 y, s32 toX, s32 toY, s32 turns)
{
    MadeMove move;
    move.mKind = kind;
    move.mLeft = left;
    move.mX = x;
    move.mY = y;
    move.mToX = toX;
    move.mToY = toY;
    move.mLandX = toX;
    move.mLandY = toY;
    move.mTakeOff = x;
    move.mTurns = turns;
    return move;
}

// The table has what a turn round and a climb took as well, and where he came down when he ran on from there
TEST(BotMap, ATableOfMovesHasTurnsClimbsAndLandings)
{
    std::vector<MadeMove> moves;
    std::string error;
    ASSERT_TRUE(MovesTable::Parse("tlf 260 0 s 0 0 f 9 : 265\nurf 260 0 p 0 -100 f 50 : 290\nrrf 216 25 s 175 -1 f 49 125 0 : 265*2\nhrf 216 0 s 75 0 f 31 : 265\n", moves, error)) << error;
    ASSERT_EQ(moves.size(), 5u);
    EXPECT_EQ(moves[0].mKind, MadeMove::Kind::eTurn);
    EXPECT_EQ(moves[0].mTurns, 9);
    EXPECT_EQ(moves[1].mKind, MadeMove::Kind::eUp);
    EXPECT_EQ(moves[1].mToY, 160);
    EXPECT_EQ(moves[3].mX, 290);
    EXPECT_EQ(moves[3].mToX, 465);
    EXPECT_EQ(moves[3].mLandX, 415);
    EXPECT_EQ(moves[3].mLandY, 216);
    EXPECT_EQ(moves[4].mLandX, moves[4].mToX);
}

// A way there and back costs a turn round where one was measured, and nothing more where none was: the search is then the one over the cells alone
TEST(BotMap, ATurnRoundCostsWhatItTookInTheGame)
{
    for (const s32 turns : {0, 9})
    {
        NavInput in = AFloorOverAnother();
        in.mMeasured = true;
        if (turns != 0)
        {
            in.mMade = {Made(MadeMove::Kind::eTurn, true, 265, 260, 265, 260, turns)};
        }
        NavGraph map;
        map.Build(in);
        const s32 end = map.NodeAt(590, 260, false);
        const s32 upper = FallsOff(map)[0].mFrom;
        const s32 below = map.NodeAt(265, 260, false);
        // (off the upper floor to the right, and back under it to the left)
        std::vector<s32> way;
        s32 total = 0;
        ASSERT_TRUE(map.FindPath(upper, below, nullptr, way, &total));
        s32 sum = 0;
        s32 sides = 0;
        for (std::size_t i = 0; i < way.size(); i++)
        {
            sum += map.Edges()[static_cast<std::size_t>(way[i])].mCost;
            sides += i > 0 && map.SideOf(map.Edges()[static_cast<std::size_t>(way[i])]) != map.SideOf(map.Edges()[static_cast<std::size_t>(way[i - 1])]) ? 1 : 0;
        }
        EXPECT_EQ(sides, 1);
        EXPECT_EQ(total, sum + turns);
        EXPECT_EQ(map.CostsFrom(upper, nullptr)[static_cast<std::size_t>(below)], total);
        EXPECT_EQ(map.CostsFrom(below, nullptr)[static_cast<std::size_t>(end)], 6 * std::abs(end - below)); // (one way: no turn)
    }
}

// He stands beside a ledge over his head. The climb takes him there, and so does a run back under it, a turn round and a running jump to it: what each took in the game
// decides (the Paramonian Temple's escape, path 9: run back towards the Paramite and jump at the ledge he had stood under)
TEST(BotMap, AJumpBackToTheLedgeHeStoodUnderLosesToTheClimb)
{
    for (const bool turnIsMeasured : {true, false})
    {
        NavInput in = AFloorOverAnother();
        in.mLines = {Line(250, 260, 610, 260, 0), Line(475, 160, 515, 160, 0)};
        NavFeature hoist = Feature(FeatureKind::eHoist, 478, 150, 502, 262);
        hoist.mDir = 2;
        in.mFeatures = {hoist};
        NavGraph plain;
        plain.Build(in);
        const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
        const s32 under = x(490);
        MadeMove jump = Made(MadeMove::Kind::eRunJump, false, under - 50, 260, under, 160, 36);
        jump.mTakeOff = under - 25;
        jump.mEnd = MadeMove::End::ePullsUp;
        MadeMove up = Made(MadeMove::Kind::eUp, false, under, 260, under, 160, 50);
        up.mEnd = MadeMove::End::ePullsUp;
        in.mMeasured = true;
        in.mMade = {jump, up};
        if (turnIsMeasured)
        {
            in.mMade.push_back(Made(MadeMove::Kind::eTurn, true, 265, 260, 265, 260, 10));
        }
        NavGraph map;
        map.Build(in);
        const auto climb = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eHoistUp; });
        ASSERT_NE(climb, map.Edges().end());
        EXPECT_EQ(climb->mCost, 50); // (the map reckons 55)
        EXPECT_TRUE(climb->mMeasured);
        const BotCore::WorldView view(map);
        const std::vector<s32> way = view.WayEdges(map.NodeAt(under + 50, 260, false), map.NodeAt(under, 160, false), true);
        ASSERT_FALSE(way.empty());
        EXPECT_EQ(map.Edges()[static_cast<std::size_t>(way.back())].mKind, turnIsMeasured ? EdgeKind::eHoistUp : EdgeKind::eRunJump);
    }
}

// The running jumps over the gap to that x of a map on which a running jump was measured that came down at landX and stood at toX: with what lies on the far floor
static std::vector<NavEdge> JumpsOverTheGap(const NavFeature& thing, s32 landX, s32 toX, bool whereHeLands = false)
{
    NavInput in = AFloorOverAnother();
    const bool door = thing.mKind == FeatureKind::eTrapDoor;
    in.mLines = {Line(250, 260, 400, 260, 0), Line(440, 260, door ? thing.mX1 : 610, 260, 0)};
    if (door)
    {
        in.mLines.push_back(Line(thing.mX2, 260, 610, 260, 0));
    }
    in.mFeatures = {thing};
    NavGraph plain;
    plain.Build(in);
    const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
    MadeMove jump = Made(MadeMove::Kind::eRunJump, false, x(315), 260, x(toX), 260, 50);
    jump.mTakeOff = x(390);
    jump.mLandX = x(landX);
    in.mMeasured = true;
    in.mMade = {jump};
    NavGraph map;
    map.Build(in);
    std::vector<NavEdge> jumps;
    std::copy_if(map.Edges().begin(), map.Edges().end(), std::back_inserter(jumps), [&](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mMeasured && map.Nodes()[static_cast<std::size_t>(e.mTo)].mX == (whereHeLands ? jump.mLandX : jump.mToX); });
    return jumps;
}

// He comes down before a trap door and runs out over it: it was shut as that was measured, and may be open now (the Paramonian Temple's escape, path 9: come down at
// 3462, dead under 3487). That is no way
TEST(BotMap, ARunOutOverATrapDoorIsNoEdge)
{
    const NavFeature door = Feature(FeatureKind::eTrapDoor, 490, 260, 540, 280);
    EXPECT_TRUE(JumpsOverTheGap(door, 465, 590).empty());
}

// The same jump come down behind it: he was in the air over the door
TEST(BotMap, AJumpOverATrapDoorIsOne)
{
    const NavFeature door = Feature(FeatureKind::eTrapDoor, 490, 260, 540, 280);
    const std::vector<NavEdge> jumps = JumpsOverTheGap(door, 565, 590);
    ASSERT_EQ(jumps.size(), 1u);
    EXPECT_EQ(jumps[0].mClear, -1);
}

// A mine where he runs out is in his way as one under his run-up is: with it gone that is a way. One he flies over is not
TEST(BotMap, ARunOutThroughAMineNeedsItGone)
{
    NavFeature mine = Feature(FeatureKind::eHazard, 512, 240, 518, 262);
    mine.mSwitch = 77;
    const std::vector<NavEdge> through = JumpsOverTheGap(mine, 465, 590);
    ASSERT_EQ(through.size(), 1u);
    EXPECT_EQ(through[0].mClear, 0);
    const std::vector<NavEdge> over = JumpsOverTheGap(mine, 565, 590);
    ASSERT_EQ(over.size(), 1u);
    EXPECT_EQ(over[0].mClear, -1);
}

// Two ways at a run, one four cells longer than the other: the cells between them are what one takes him who runs on
TEST(BotMap, ACellCostsWhatALongerRunTookMore)
{
    NavInput in = AFloorOverAnother();
    for (const auto& [cells, turns] : std::map<s32, s32>{{6, 39}, {10, 55}})
    {
        in.mMade.push_back(Made(MadeMove::Kind::eRun, false, 265, 260, 265 + 25 * cells, 260, turns));
        in.mMade.back().mTakeOff = in.mMade.back().mToX;
    }
    for (const bool measured : {true, false})
    {
        in.mMeasured = measured;
        NavGraph map;
        map.Build(in);
        EXPECT_EQ(map.TurnsOfACell(false), measured ? 4 : 0);
        EXPECT_EQ(map.TurnsOfACell(true), 0);
    }
}

// He comes down on a ledge's floor, runs on and jumps again before he would have stood: where he came down is a cell of his way as well (the Paramonian Temple's
// escape, path 9: over the gap to 3512 and up from 3487, which who slides to a stand at 3462 has to turn back for)
TEST(BotMap, WhoRunsOnIsWhereHeComesDown)
{
    const NavFeature nothing = Feature(FeatureKind::eSoftLanding, 1, 1, 2, 2);
    const std::vector<NavEdge> stands = JumpsOverTheGap(nothing, 490, 590);
    ASSERT_EQ(stands.size(), 1u);
    const std::vector<NavEdge> lands = JumpsOverTheGap(nothing, 490, 590, true);
    ASSERT_EQ(lands.size(), 1u);
    EXPECT_EQ(lands[0].mX, stands[0].mX);
    EXPECT_NE(lands[0].mTo, stands[0].mTo);
    EXPECT_TRUE(JumpsOverTheGap(nothing, 590, 590, true).size() == 1u); // (he stood where he came down: one edge)
}

// He comes down on the last cells of a screen and slides on to the next one: the gap between the two is no ground he ran over
TEST(BotMap, TheRunOutOverTheEndOfAScreenIsItsCells)
{
    NavInput in = AFloorOverAnother();
    in.mLines = {Line(250, 260, 400, 260, 0), Line(490, 260, 1700, 260, 0)};
    NavGraph plain;
    plain.Build(in);
    const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
    const s32 lands = x(610);
    const s32 stands = plain.StepX(plain.StepX(lands, 1, false), 1, false); // (two cells on, on the next screen)
    ASSERT_GT(stands, lands + 300);
    MadeMove jump = Made(MadeMove::Kind::eRunJump, false, x(315), 260, stands, 260, 50);
    jump.mTakeOff = x(390);
    jump.mLandX = lands;
    in.mMade = {jump};
    for (const auto& [cells, turns] : std::map<s32, s32>{{6, 39}, {10, 55}}) // (four turns a cell)
    {
        in.mMade.push_back(Made(MadeMove::Kind::eRun, false, 265, 260, 265 + 25 * cells, 260, turns));
        in.mMade.back().mTakeOff = in.mMade.back().mToX;
    }
    in.mMeasured = true;
    NavGraph map;
    map.Build(in);
    const auto edge = std::find_if(map.Edges().begin(), map.Edges().end(), [&](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mMeasured && map.Nodes()[static_cast<std::size_t>(e.mTo)].mX == lands; });
    ASSERT_NE(edge, map.Edges().end());
    EXPECT_EQ(edge->mCost, 50 - 2 * 4);
}

// Along a floor he can walk no jump is wanted, whatever shuts that floor off by a switch: it stops the jump as well. Over a gap in it the jump is the way
TEST(BotMap, AJumpAlongAFloorWithADoorOnItIsNoWay)
{
    for (const bool gap : {false, true})
    {
        NavInput in = AFloorOverAnother();
        in.mLines = {Line(250, 260, gap ? 400 : 700, 260, 0), Line(490, 260, 700, 260, 0)};
        in.mLines.resize(gap ? 2 : 1);
        NavFeature door = Feature(FeatureKind::eBarrier, 515, 200, 525, 260);
        door.mSwitch = 77;
        door.mSolid = true;
        in.mFeatures = {door};
        NavGraph plain;
        plain.Build(in);
        const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
        MadeMove jump = Made(MadeMove::Kind::eRunJump, false, x(340), 260, x(560), 260, 45);
        jump.mTakeOff = x(390);
        in.mMeasured = true;
        in.mMade = {jump};
        NavGraph map;
        map.Build(in);
        const auto made = std::count_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mMeasured; });
        EXPECT_EQ(made, gap ? 1 : 0);
    }
}

// Down a step: the wall that holds up its floor is behind him as he falls. One that stands on beyond the floor's end keeps him from the cell the map says
TEST(BotMap, TheWallUnderTheEndOfAFloorIsNotInTheWayOfAFall)
{
    for (const bool under : {true, false})
    {
        NavInput in = AFloorOverAnother();
        const s32 end = 400;
        const s32 wall = under ? end : end + 6;
        in.mLines = {Line(250, 160, end, 160, 0), Line(end, 200, 610, 200, 0), Line(wall, under ? 160 : 150, wall, 200, static_cast<s32>(eLineTypes::eWallLeft_1))};
        NavGraph map;
        map.Build(in);
        const auto fall = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eFall && !e.mLeft; });
        ASSERT_NE(fall, map.Edges().end());
        ASSERT_GT(map.Nodes()[static_cast<std::size_t>(fall->mTo)].mX, wall);
        const BotCore::WorldView view(map);
        const std::vector<s32> way = view.WayEdges(fall->mFrom, fall->mTo);
        ASSERT_FALSE(way.empty());
        EXPECT_EQ(way.front() == static_cast<s32>(fall - map.Edges().begin()), under);
    }
}

// A jump past a slam door that comes down on a mine: with the mine gone the door is still shut, and the way is open only once its switch is on
TEST(BotMap, ADoorIsShutBehindAMineThatIsGoneToo)
{
    NavInput in = AFloorOverAnother();
    in.mLines = {Line(250, 260, 400, 260, 0), Line(490, 260, 700, 260, 0)};
    NavGraph plain;
    plain.Build(in);
    const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
    NavFeature door = Feature(FeatureKind::eBarrier, 515, 200, 525, 260);
    door.mSwitch = 77;
    door.mSolid = true;
    door.mStartClosed = true;
    NavFeature mine = Feature(FeatureKind::eHazard, x(590) - 5, 240, x(590) + 5, 262);
    mine.mSwitch = 88;
    in.mFeatures = {door, mine};
    MadeMove jump = Made(MadeMove::Kind::eRunJump, false, x(340), 260, x(590), 260, 45);
    jump.mTakeOff = x(390);
    in.mMeasured = true;
    in.mMade = {jump};
    NavGraph map;
    map.Build(in);
    const auto made = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mMeasured; });
    ASSERT_NE(made, map.Edges().end());
    ASSERT_EQ(made->mClear, 1);
    BotCore::WorldView view(map);
    view.SetTrue(BotCore::SwitchIs(88, 1));
    EXPECT_TRUE(view.GateIsShut(*made));
    view.SetTrue(BotCore::SwitchIs(77, 1));
    EXPECT_FALSE(view.GateIsShut(*made));
}

// The game threw him out of a well on to a ledge's edge, where his hands hold: that is where the way through it leads, not where the throw is reckoned to come down.
// With its switch on it threw him elsewhere, and that is the other way's end
TEST(BotMap, AWellLeadsWhereTheGameLeftHim)
{
    NavInput in = AFloorOverAnother();
    NavFeature well = Feature(FeatureKind::eWellLocal, 290, 236, 315, 262);
    well.mSwitch = 77;
    well.mC = 450;
    well.mD = 250;
    well.mOnC = 550;
    well.mOnD = 250;
    in.mFeatures = {well};
    NavGraph plain;
    plain.Build(in);
    const auto wells = [](const NavGraph& map) {
        std::vector<NavEdge> found;
        std::copy_if(map.Edges().begin(), map.Edges().end(), std::back_inserter(found), [](const NavEdge& e) { return e.mKind == EdgeKind::eWell && e.mWhen >= 0; });
        return found;
    };
    ASSERT_GE(wells(plain).size(), 2u);
    ASSERT_EQ(plain.Nodes()[static_cast<std::size_t>(wells(plain)[0].mTo)].mY, 260);
    const NavNode& at = plain.Nodes()[static_cast<std::size_t>(wells(plain)[0].mFrom)];
    MadeMove off;
    off.mKind = MadeMove::Kind::eWell;
    off.mEnd = MadeMove::End::ePullsUp;
    off.mX = at.mX;
    off.mY = at.mY;
    off.mToX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(390, 160, false))].mX;
    off.mToY = 160;
    off.mTurns = 130;
    MadeMove on = off;
    on.mKind = MadeMove::Kind::eWellOn;
    on.mEnd = MadeMove::End::eStands;
    on.mToX = plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(500, 260, false))].mX;
    on.mToY = 260;
    on.mTurns = 90;
    in.mMeasured = true;
    in.mMade = {off, on};
    NavGraph map;
    map.Build(in);
    const std::vector<NavEdge> made = wells(map);
    ASSERT_EQ(made.size(), wells(plain).size());
    for (const NavEdge& edge : made)
    {
        const MadeMove& its = edge.mWhen == 1 ? on : off;
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(edge.mTo)].mX, its.mToX);
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(edge.mTo)].mY, its.mToY);
        EXPECT_EQ(edge.mHung, edge.mWhen == 0);
        EXPECT_EQ(edge.mCost, its.mTurns);
    }
}

// Two mines on the run-up of a jump: each has to be got rid of, and the way counts each until it is gone
TEST(BotMap, EveryMineOnTheRunUpCounts)
{
    NavInput in = AFloorOverAnother();
    in.mLines = {Line(250, 260, 480, 260, 0), Line(560, 260, 800, 260, 0)};
    NavGraph plain;
    plain.Build(in);
    const auto x = [&plain](s32 at) { return plain.Nodes()[static_cast<std::size_t>(plain.NodeAt(at, 260, false))].mX; };
    for (const s32 at : {390, 440})
    {
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, x(at) - 5, 240, x(at) + 5, 262));
        in.mFeatures.back().mSwitch = 70 + at;
    }
    MadeMove jump = Made(MadeMove::Kind::eRunJump, false, x(365), 260, x(600), 260, 45);
    jump.mTakeOff = x(465);
    in.mMeasured = true;
    in.mMade = {jump};
    NavGraph map;
    map.Build(in);
    const auto made = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eRunJump && e.mMeasured; });
    ASSERT_NE(made, map.Edges().end());
    EXPECT_EQ(made->mClear, 0);
    EXPECT_EQ(made->mMinesOnIt, (std::vector<s32>{0, 1}));
    EXPECT_EQ(made->MinesBeside({}), 1);
    EXPECT_EQ(made->MinesBeside({0}), 1);
    EXPECT_EQ(made->MinesBeside({1}), 0);
}

// ---- the rest of the real map: rolls and runs off a floor's end, hops let go of, floors the level has twice ----

static NavInput AFloorOverALedgeOverAnother()
{
    NavInput in = AFloorOverAnother();
    in.mLines.push_back(Line(450, 220, 610, 220, 0)); // (a ledge out to the right, between the two)
    return in;
}

// The step off the right end of the upper floor to the floor below (the cell the map reckons), and what the game made of a roll or a run off that end
static std::vector<MadeMove> OffTheEnd(const NavGraph& reckoned, MadeMove::Kind other, s32 otherToX, s32 otherToY)
{
    const NavEdge fall = FallsOff(reckoned)[0];
    const NavNode& from = reckoned.Nodes()[static_cast<std::size_t>(fall.mFrom)];
    const NavNode& to = reckoned.Nodes()[static_cast<std::size_t>(fall.mTo)];
    MadeMove inTheCell = Made(other, false, from.mX, from.mY, otherToX, otherToY, 30);
    MadeMove rolledIn = Made(other, false, from.mX - NavGraph::GridStep(false), from.mY, otherToX, otherToY, 34);
    rolledIn.mTakeOff = from.mX;
    return {Made(MadeMove::Kind::eStepOff, false, from.mX, from.mY, to.mX, to.mY, 40), inTheCell, rolledIn};
}

TEST(BotMap, TheTableHasRollsRunsAndHopsLetGo)
{
    std::vector<MadeMove> moves;
    std::string error;
    ASSERT_TRUE(MovesTable::Parse("crf 160 25 s 100 60 f 30 : 375\nxlf 160 -75 o : 475\nlrf 160 0 s 100 100 f 50 : 400\nolf 160 0 n : 250\n", moves, error)) << error;
    ASSERT_EQ(moves.size(), 4u);
    EXPECT_EQ(moves[0].mKind, MadeMove::Kind::eRollOff);
    EXPECT_EQ(moves[0].StartX(), 400); // (rolled in from the cell before: the map's edge begins in the end cell)
    EXPECT_EQ(moves[0].mToX, 475);
    EXPECT_EQ(moves[1].mKind, MadeMove::Kind::eRunOff);
    EXPECT_EQ(moves[1].mEnd, MadeMove::End::eOffTheScreens);
    EXPECT_TRUE(moves[1].IsSaid());
    EXPECT_EQ(moves[2].mKind, MadeMove::Kind::eHopLetGo);
    EXPECT_EQ(moves[3].mEnd, MadeMove::End::eNotBegun);
    EXPECT_TRUE(moves[0].Crosses() && moves[1].Crosses() && moves[2].Crosses());
}

// A move that took him off the path's screens, or that the game does not let begin, is an answer: what the map reckoned of it goes
TEST(BotMap, OffTheScreensAndNotBegunAreAnswers)
{
    NavGraph reckoned;
    reckoned.Build(AFloorOverAnother());
    for (const MadeMove::End end : {MadeMove::End::eOffTheScreens, MadeMove::End::eNotBegun})
    {
        NavInput in = AFloorOverAnother();
        in.mMeasured = true;
        in.mMade = {OffTheEnd(reckoned, MadeMove::Kind::eRollOff, 0, 0)[0]};
        in.mMade[0].mEnd = end;
        NavGraph map;
        map.Build(in);
        EXPECT_TRUE(FallsOff(map).empty());
    }
}

// A roll off the end of a floor that ends on another floor than a step off it is a way of its own, played by a roll; the step's edge is then only walked
TEST(BotMap, ARollOffThatEndsOnAnotherFloorIsAWayOfItsOwn)
{
    NavGraph reckoned;
    reckoned.Build(AFloorOverALedgeOverAnother());
    ASSERT_EQ(FallsOff(reckoned).size(), 1u);
    const s32 below = reckoned.Nodes()[static_cast<std::size_t>(FallsOff(reckoned)[0].mTo)].mY;
    const s32 ledge = reckoned.NodeAt(475, 220, false);
    ASSERT_GE(ledge, 0);
    ASSERT_EQ(below, 260);
    for (const bool onTheLedge : {true, false})
    {
        NavInput in = AFloorOverALedgeOverAnother();
        in.mMeasured = true;
        in.mMade = OffTheEnd(reckoned, MadeMove::Kind::eRollOff, reckoned.Nodes()[static_cast<std::size_t>(ledge)].mX, onTheLedge ? 220 : 260);
        NavGraph map;
        map.Build(in);
        const std::vector<NavEdge> falls = FallsOff(map);
        ASSERT_EQ(falls.size(), onTheLedge ? 2u : 1u);
        const auto rolled = std::find_if(falls.begin(), falls.end(), [](const NavEdge& e) { return e.mCrouched; });
        const auto walked = std::find_if(falls.begin(), falls.end(), [](const NavEdge& e) { return !e.mCrouched; });
        ASSERT_NE(walked, falls.end());
        EXPECT_EQ(walked->mOnlyWalked, onTheLedge);
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(walked->mTo)].mY, 260);
        ASSERT_EQ(rolled != falls.end(), onTheLedge);
        if (onTheLedge)
        {
            EXPECT_EQ(rolled->mTo, map.NodeAt(475, 220, false));
            EXPECT_TRUE(rolled->mMeasured);
            // (from a stand: down, then the way held until he is on that floor)
            const auto at = std::find_if(map.Edges().begin(), map.Edges().end(), [&](const NavEdge& e) { return e.mKind == EdgeKind::eFall && e.mCrouched && e.mFrom == rolled->mFrom; });
            const BotCore::Line line = BotCore::WayLine(map, {static_cast<s32>(at - map.Edges().begin())}, Gait::eWalk);
            ASSERT_GE(line.size(), 2u);
            EXPECT_EQ(line[0].mKind, BotCore::Step::Kind::ePress);
            EXPECT_EQ(line[0].mBits, static_cast<u32>(Btn::eDown));
            EXPECT_EQ(line[1].mKind, BotCore::Step::Kind::eHoldUntil);
        }
    }
}

// Rolled in from the cell before and from a crouch in the end cell he came down on different floors: no line can say which it plays, so the roll is no way, and the step is only walked
TEST(BotMap, ARollOffThatHangsOnHowHeRollsInIsNoWay)
{
    NavGraph reckoned;
    reckoned.Build(AFloorOverALedgeOverAnother());
    NavInput in = AFloorOverALedgeOverAnother();
    in.mMeasured = true;
    in.mMade = OffTheEnd(reckoned, MadeMove::Kind::eRollOff, 475, 220);
    in.mMade[2].mToX = in.mMade[0].mToX;
    in.mMade[2].mToY = 260;
    NavGraph map;
    map.Build(in);
    const std::vector<NavEdge> falls = FallsOff(map);
    ASSERT_EQ(falls.size(), 1u);
    EXPECT_FALSE(falls[0].mCrouched);
    EXPECT_TRUE(falls[0].mOnlyWalked);
}

// From a stand in the end cell down did not crouch him (it climbs down there), or the roll ended with a pull up: a line that comes to that cell on his feet has no
// such roll, whatever a roll from the cell before did
TEST(BotMap, ARollOffTheGameDidNotMakeFromAStandIsNoWayFromAStand)
{
    NavGraph reckoned;
    reckoned.Build(AFloorOverALedgeOverAnother());
    for (const bool pullsUp : {true, false})
    {
        NavInput in = AFloorOverALedgeOverAnother();
        in.mMeasured = true;
        in.mMade = OffTheEnd(reckoned, MadeMove::Kind::eRollOff, 475, 220);
        if (pullsUp)
        {
            in.mMade[1].mEnd = MadeMove::End::ePullsUp;
            in.mMade[2].mEnd = MadeMove::End::ePullsUp;
        }
        else
        {
            in.mMade[1].mEnd = MadeMove::End::eNotBegun;
        }
        NavGraph map;
        map.Build(in);
        for (const NavEdge& fall : FallsOff(map))
        {
            EXPECT_FALSE(fall.mCrouched);
        }
    }
}

// Off the end at a run he came down on another floor than by a step: the step's edge is not run through (nor rolled into)
TEST(BotMap, AFallARunEndsElsewhereIsOnlyWalked)
{
    NavGraph reckoned;
    reckoned.Build(AFloorOverALedgeOverAnother());
    for (const bool elsewhere : {true, false})
    {
        NavInput in = AFloorOverALedgeOverAnother();
        in.mMeasured = true;
        in.mMade = OffTheEnd(reckoned, MadeMove::Kind::eRunOff, 475, elsewhere ? 220 : 260);
        NavGraph map;
        map.Build(in);
        const std::vector<NavEdge> falls = FallsOff(map);
        ASSERT_EQ(falls.size(), 1u); // (a run off makes no edge)
        EXPECT_EQ(falls[0].mOnlyWalked, elsewhere);
    }
}

// The level has the same floor twice: the game's move from the place is the move from both floors' cells there, and neither keeps what was reckoned
TEST(BotMap, AFloorTheLevelHasTwiceTakesTheGamesMovesOnBoth)
{
    NavInput twice = AFloorOverAnother();
    twice.mLines.push_back(twice.mLines[0]);
    NavGraph reckoned;
    reckoned.Build(twice);
    ASSERT_EQ(FallsOff(reckoned).size(), 2u);
    const NavNode from = reckoned.Nodes()[static_cast<std::size_t>(FallsOff(reckoned)[0].mFrom)];
    const s32 farther = reckoned.Nodes()[static_cast<std::size_t>(FallsOff(reckoned)[0].mTo)].mX + 2 * NavGraph::GridStep(false);
    twice.mMeasured = true;
    twice.mMade = {Made(MadeMove::Kind::eStepOff, false, from.mX, from.mY, farther, 260, 47)};
    NavGraph map;
    map.Build(twice);
    const std::vector<NavEdge> falls = FallsOff(map);
    ASSERT_EQ(falls.size(), 2u);
    EXPECT_NE(falls[0].mFrom, falls[1].mFrom);
    for (const NavEdge& fall : falls)
    {
        EXPECT_TRUE(fall.mMeasured);
        EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(fall.mTo)].mX, farther);
    }
}
