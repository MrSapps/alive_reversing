#include "BotTestsShared.hpp"
#include "Bot/World/MoveProbe.hpp"
#include "Bot/World/MovesTable.hpp"
#include "../AliveLibAE/FootSwitch.hpp"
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

static NavInput AFloorOverAnother()
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 160, 400, 160, 0), Line(250, 260, 610, 260, 0)};
    return in;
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
