#include "../NavGraphHelpers.hpp"
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <set>
#include <tuple>

namespace Bot {

// What the probe's answer does not stand for (MoveProbe): only what hangs on the state the path is in, for it was measured with every lift at its first stop, every trap
// door and every well as the path begins: a way through a well, on to or off a lift or a trap door
static bool IsNotTried(const NavEdge& edge, const std::vector<NavNode>& nodes)
{
    const auto moves = [&nodes](s32 cell) { return nodes[static_cast<std::size_t>(cell)].mLiftStop >= 0 || nodes[static_cast<std::size_t>(cell)].mTrapDoor >= 0; };
    return edge.mWell >= 0 || edge.mOnTrap >= 0 || edge.mShaft >= 0 || moves(edge.mFrom) || moves(edge.mTo);
}

// How the keys of a fall or a hop go: the same edge played another way is another move of the game's
enum class How : u8
{
    ePlain,
    eRolled, // off the floor's end by a roll
    eLetGo,  // a hop to a ledge his hands let go of
    eRan,    // off the floor's end at a run
};

static How HowOf(const MadeMove& move)
{
    return move.mKind == MadeMove::Kind::eRollOff ? How::eRolled : move.mKind == MadeMove::Kind::eHopLetGo ? How::eLetGo : move.mKind == MadeMove::Kind::eRunOff ? How::eRan : How::ePlain;
}

bool NavGraph::IsRolledOff(const NavEdge& edge) const
{
    return edge.mKind == EdgeKind::eFall && (edge.mCrouched || mNodes[static_cast<std::size_t>(edge.mFrom)].mLow);
}

// The game's answer is looked up by where the cell is: a level may have the same floor twice, and both floors' cells are that place
using Asked = std::tuple<s32, s32, bool, EdgeKind, bool, s32, How>;

static Asked AskedOf(const NavNode& from, EdgeKind kind, bool left, s32 takeOff, How how)
{
    return std::make_tuple(from.mX, from.mY, from.mHalf, kind, left, kind == EdgeKind::eRunJump ? takeOff : 0, how);
}

static const s32 kNothingClearsIt = -2; // packing: no feature has it

s32 NavEdge::MinesBeside(const std::vector<s32>& gone) const
{
    const auto lies = [&](s32 mine) { return mine != mClear && std::find(gone.begin(), gone.end(), mine) == gone.end(); };
    return static_cast<s32>(std::count_if(mMinesOnIt.begin(), mMinesOnIt.end(), lies));
}

static EdgeKind KindOf(const MadeMove& move)
{
    const bool hop = move.mKind == MadeMove::Kind::eHop || move.mKind == MadeMove::Kind::eHopLetGo;
    return hop ? EdgeKind::eHop : move.mKind == MadeMove::Kind::eRunJump ? EdgeKind::eRunJump : EdgeKind::eFall;
}

// The cells he walks to from each, a step of the map's walks at a time. Past an electric wall or a slam door too: shut it stops a jump there as it stops a walk
static std::map<s32, std::vector<s32>> WalksOf(const std::vector<NavEdge>& edges)
{
    std::map<s32, std::vector<s32>> walks;
    for (const NavEdge& edge : edges)
    {
        if (edge.mKind == EdgeKind::eWalk)
        {
            walks[edge.mFrom].push_back(edge.mTo);
        }
    }
    return walks;
}

// He walks there: no jump is wanted, on one floor or from one screen's to the next. Not over what is in the way (a mine, a trap door)
bool NavGraph::WalksThereToo(const std::map<s32, std::vector<s32>>& walks, s32 from, s32 to) const
{
    static const s32 kCells = 12; // search: farther than any jump goes
    std::set<s32> seen = {from};
    std::vector<s32> at = {from};
    for (s32 cell = 0; cell < kCells && !at.empty(); cell++)
    {
        std::vector<s32> next;
        for (const s32 a : at)
        {
            const auto steps = walks.find(a);
            for (const s32 b : steps == walks.end() ? std::vector<s32>() : steps->second)
            {
                const NavNode& node = mNodes[static_cast<std::size_t>(b)];
                if (b == to)
                {
                    return true;
                }
                if (!node.mHazard && node.mTrapDoor < 0 && seen.insert(b).second)
                {
                    next.push_back(b);
                }
            }
        }
        at = std::move(next);
    }
    return false;
}

// The things that lie in the cells he runs over to his take-off (the path was measured without them): the features that have to be gone first.
// False: one that can not be got rid of
bool NavGraph::RunUpIsFree(const NavEdge& jump, std::vector<s32>& mines) const
{
    const NavNode& from = mNodes[static_cast<std::size_t>(jump.mFrom)];
    const s32 step = GridStep(from.mHalf) * (jump.mLeft ? -1 : 1);
    for (s32 x = from.mX + step; (jump.mX - x) * step >= 0; x += step)
    {
        const s32 cell = NodeOnLine(from.mLine, x);
        const NavNode* node = cell >= 0 ? &mNodes[static_cast<std::size_t>(cell)] : nullptr;
        if (node && node->mHazard && std::abs(node->mX - x) * 2 <= std::abs(step))
        {
            if (node->mClear < 0)
            {
                return false;
            }
            mines.push_back(node->mClear);
        }
    }
    return true;
}

// He came down short of where he stood, and was on the floor in between: on a trap door that was shut as it was measured, or beside a lift that was there then (false:
// the move was not made as he would make it now), or over things the path was measured without (mines: their features, kNothingClearsIt for one that can not be got rid of)
bool NavGraph::RunOutIsFloor(const MadeMove& move, std::vector<s32>& mines) const
{
    const s32 way = move.mToX < move.mLandX ? -1 : 1;
    for (s32 x = move.mLandX; move.mEnd == MadeMove::End::eStands && (move.mToX - x) * way > 0; x += way * GridStep(move.mToHalf))
    {
        const s32 cell = NodeAt(x, move.mLandY, move.mToHalf);
        const NavNode* node = cell >= 0 ? &mNodes[static_cast<std::size_t>(cell)] : nullptr;
        if (node && (node->mTrapDoor >= 0 || node->mLiftStop >= 0))
        {
            return false;
        }
        mines.insert(mines.end(), node && node->mHazard ? 1 : 0, node && node->mClear >= 0 ? node->mClear : kNothingClearsIt);
    }
    return true;
}

// The edge or the hoist whose ledge he pulled himself up on: the one over or under that cell whose top is nearest to its floor (-1: the level names none)
s32 NavGraph::LedgeOf(const NavNode& up) const
{
    s32 best = -1;
    const auto off = [&](s32 feature) { return std::abs(mInput.mFeatures[static_cast<std::size_t>(feature)].mY1 - up.mY); };
    for (std::size_t i = 0; i < mInput.mFeatures.size(); i++)
    {
        const NavFeature& f = mInput.mFeatures[i];
        const bool its = (f.mKind == FeatureKind::eEdge || f.mKind == FeatureKind::eHoist) && (f.mAnyScale || f.mHalf == up.mHalf) && up.mX >= f.mX1 && up.mX <= f.mX2;
        best = its && (best < 0 || off(static_cast<s32>(i)) < off(best)) ? static_cast<s32>(i) : best;
    }
    return best;
}

// The lift's stop whose shaft he goes down or over from the floor he leaves (-1: none): each lift stood where the path has it as the move was made. At that stop its
// platform is floor there, and he comes down on it
s32 NavGraph::ShaftHeCrosses(const NavNode& from, s32 downX) const
{
    const s32 step = GridStep(from.mHalf) * (downX < from.mX ? -1 : 1);
    for (s32 x = from.mX + step; (downX - x) * step >= 0; x += step)
    {
        const s32 cell = NodeAt(x, from.mY, from.mHalf);
        const s32 stop = cell < 0 ? -1 : mNodes[static_cast<std::size_t>(cell)].mLiftStop;
        if (stop >= 0 && !mInput.mFeatures[static_cast<std::size_t>(stop)].mA)
        {
            return stop;
        }
    }
    return -1;
}

// A hop, a fall or a running jump the map reckons that the game has made from that cell, by the same keys: the game's word stands, wherever it took him (not where he
// came down on a floor the map has no cell of: there it can not say where that is). A hop the game made without his hands catching a ledge is none that lets go of one
void NavGraph::DropWhatTheGameHasTried(std::vector<NavEdge>& edges) const
{
    std::set<Asked> tried;
    for (const MadeMove& move : mInput.mMade)
    {
        std::vector<s32> mines;
        const s32 from = move.Crosses() ? NodeAt(move.StartX(), move.mY, move.mHalf) : -1;
        if (from >= 0 && RunOutIsFloor(move, mines) && move.IsSaid() && (!move.Lands() || NodeAt(move.mToX, move.mToY, move.mToHalf) >= 0))
        {
            tried.insert(AskedOf(mNodes[static_cast<std::size_t>(from)], KindOf(move), move.mLeft, move.mTakeOff, HowOf(move)));
        }
    }
    const auto isTried = [&](const NavEdge& e) {
        const NavNode& from = mNodes[static_cast<std::size_t>(e.mFrom)];
        const How how = IsRolledOff(e) ? How::eRolled : e.mKind == EdgeKind::eHop && e.mLetsGo ? How::eLetGo : How::ePlain;
        const bool said = tried.count(AskedOf(from, e.mKind, e.mLeft, e.mX, how)) != 0 || (how == How::eLetGo && tried.count(AskedOf(from, e.mKind, e.mLeft, e.mX, How::ePlain)) != 0);
        return !IsNotTried(e, mNodes) && said;
    };
    edges.erase(std::remove_if(edges.begin(), edges.end(), isTried), edges.end());
}

// Another way the game went off the same end of a floor (by a step, a roll or a run: `by`) that ends on another floor, or with his hands on a ledge for his feet on a
// floor (null: none does, or none was made). On the same floor a line walks on to the edge's cell. One that did not begin (a wall in its run-up) says nothing of where it ends
static const MadeMove* EndsOtherwise(const NavGraph& map, const std::vector<MadeMove>& moves, const MadeMove& move, MadeMove::Kind by)
{
    const auto cell = [&map](const MadeMove& m) {
        const s32 to = m.Lands() ? map.NodeAt(m.mToX, m.mToY, m.mToHalf) : -1;
        return to < 0 ? -1 : map.Nodes()[static_cast<std::size_t>(to)].mLine;
    };
    for (const MadeMove& other : moves)
    {
        const bool its = other.mKind == by && other.IsSaid() && other.mEnd != MadeMove::End::eNotBegun && other.StartX() == move.StartX() && other.mY == move.mY && other.mHalf == move.mHalf && other.mLeft == move.mLeft;
        if (its && &other != &move && (other.mEnd != move.mEnd || cell(other) != cell(move)))
        {
            return &other;
        }
    }
    return nullptr;
}

// A roll off the end of a floor is a way of its own where it is the same from a crouch in the end cell and from one in the cell before (a line plays either), and
// where a step off that end does not end the same (there the step's edge is his way by a roll too, as it was before rolls were measured)
static bool IsAWayOfItsOwn(const NavGraph& map, const std::vector<MadeMove>& moves, const MadeMove& roll)
{
    const bool stepIsTheSame = std::any_of(moves.begin(), moves.end(), [&](const MadeMove& m) { return m.mKind == MadeMove::Kind::eStepOff && m.IsSaid() && m.StartX() == roll.StartX() && m.mY == roll.mY && m.mHalf == roll.mHalf && m.mLeft == roll.mLeft; }) && !EndsOtherwise(map, moves, roll, MadeMove::Kind::eStepOff);
    return !EndsOtherwise(map, moves, roll, MadeMove::Kind::eRollOff) && !stepIsTheSame;
}

// A running jump the probe began where he can not stand: it put him there on his feet all the same, and no game does (he rolls there). It is no move of his
static bool BeganUnderALowCeiling(const NavGraph& map, const MadeMove& move)
{
    const s32 cell = map.NodeAt(move.mX, move.mY, move.mHalf);
    return move.mKind == MadeMove::Kind::eRunJump && cell >= 0 && map.Nodes()[static_cast<std::size_t>(cell)].mLow;
}

// Where a running jump ends hangs on how he comes to its take-off, and he comes from wherever he stood: of the run-ups to one take-off the longest the game has
// made is what a run from farther off does too. A shorter one that ends elsewhere is another jump, and no way (null: not a running jump)
static const MadeMove* AtFullRun(const NavGraph& map, const std::vector<MadeMove>& moves, const MadeMove& jump)
{
    const auto runUp = [](const MadeMove& move) { return std::abs(move.mTakeOff - move.mX); };
    // (he is where he was: a shut gate or a wall before him, and no run came of it. That says nothing of a run that begins past it)
    const auto stayed = [](const MadeMove& move) { return move.mEnd == MadeMove::End::eStands && move.mToX == move.mX && move.mToY == move.mY; };
    const MadeMove* longest = nullptr;
    for (const MadeMove& move : moves)
    {
        const bool same = move.mKind == MadeMove::Kind::eRunJump && jump.mKind == move.mKind && move.mEnd != MadeMove::End::eNotSeen && !stayed(move) && move.mTakeOff == jump.mTakeOff && move.mY == jump.mY && move.mHalf == jump.mHalf && move.mLeft == jump.mLeft && !BeganUnderALowCeiling(map, move);
        longest = same && (!longest || runUp(move) > runUp(*longest)) ? &move : longest;
    }
    return longest;
}

// The edge of a move that took him to another cell, priced by the turns it took him. False: he need not, or can not, go that way by it
bool NavGraph::EdgeOfAMove(const MadeMove& move, const std::map<s32, std::vector<s32>>& walks, NavEdge& edge) const
{
    edge.mFrom = NodeAt(move.StartX(), move.mY, move.mHalf);
    edge.mTo = move.Lands() ? NodeAt(move.mToX, move.mToY, move.mToHalf) : -1;
    if (!move.Crosses() || edge.mFrom < 0 || edge.mTo < 0 || edge.mFrom == edge.mTo || BeganUnderALowCeiling(*this, move) || WalksThereToo(walks, edge.mFrom, edge.mTo))
    {
        return false;
    }
    const NavNode& from = mNodes[static_cast<std::size_t>(edge.mFrom)];
    const NavNode& to = mNodes[static_cast<std::size_t>(edge.mTo)];
    const bool pullsUp = move.mEnd == MadeMove::End::ePullsUp;
    // (a run off is no edge of its own: it only says where a step's edge is not run through. Nor is a roll off from a stand that ends with a pull up: a line holds no up
    // for it; nor one the game made only from the cell before, where he can stand in the end cell: down did not crouch him there)
    const bool rolledIn = move.mX != move.StartX();
    if (move.mKind == MadeMove::Kind::eRunOff || (move.mKind == MadeMove::Kind::eRollOff && (!IsAWayOfItsOwn(*this, mInput.mMade, move) || ((pullsUp || rolledIn) && !from.mLow))))
    {
        return false;
    }
    edge.mKind = KindOf(move);
    edge.mLeft = move.mLeft;
    edge.mCost = move.mTurns;
    edge.mMeasured = true;
    edge.mLandX = move.mLandX;
    edge.mX = edge.mKind == EdgeKind::eRunJump ? move.mTakeOff : 0;
    edge.mHung = (edge.mKind == EdgeKind::eFall && pullsUp) || move.mKind == MadeMove::Kind::eHopLetGo;
    edge.mLetsGo = move.mKind == MadeMove::Kind::eHopLetGo;
    edge.mCrouched = move.mKind == MadeMove::Kind::eRollOff && !from.mLow; // (from under a low ceiling every fall is rolled)
    edge.mOnlyWalked = move.mKind == MadeMove::Kind::eStepOff && (EndsOtherwise(*this, mInput.mMade, move, MadeMove::Kind::eRollOff) || EndsOtherwise(*this, mInput.mMade, move, MadeMove::Kind::eRunOff));
    edge.mFeature = BarrierBetween(from.mX, to.mX, from.mY, from.mHalf);
    edge.mFeature = edge.mFeature < 0 && pullsUp && !edge.mHung ? LedgeOf(to) : edge.mFeature;
    const MadeMove* full = AtFullRun(*this, mInput.mMade, move);
    if (full && (full->mEnd != move.mEnd || NodeAt(full->mToX, full->mToY, full->mToHalf) != edge.mTo))
    {
        return false;
    }
    std::vector<s32> runOut;
    const bool floor = RunOutIsFloor(move, runOut);
    const bool blown = std::count(runOut.begin(), runOut.end(), kNothingClearsIt) != 0 || (to.mHazard && to.mClear < 0); // (he comes down on what can not be got rid of: the path was measured without it)
    const bool free = edge.mKind != EdgeKind::eRunJump || RunUpIsFree(edge, edge.mMinesOnIt);
    edge.mMinesOnIt.insert(edge.mMinesOnIt.end(), runOut.begin(), runOut.end());
    edge.mRunUpClear = edge.mMinesOnIt.empty() ? -1 : edge.mMinesOnIt.front();
    std::sort(edge.mMinesOnIt.begin(), edge.mMinesOnIt.end()); // (one that lies in two cells is one)
    edge.mMinesOnIt.erase(std::unique(edge.mMinesOnIt.begin(), edge.mMinesOnIt.end()), edge.mMinesOnIt.end());
    const bool his = floor && !blown && !IsNotTried(edge, mNodes) && free;
    edge.mShaft = his ? ShaftHeCrosses(from, move.mLandX) : -1;
    return his;
}

// Who runs on is where he came down, not where the probe had him slide to a stand: from there he takes off again, or turns. The same jump to that cell, for the turns without
// the run-out (who does stop walks back: its run-out is floor all the same). False: he stood where he came down
bool NavGraph::EndsWhereHeComesDown(const std::map<s32, std::vector<s32>>& walks, NavEdge& edge) const
{
    const NavNode& stood = mNodes[static_cast<std::size_t>(edge.mTo)];
    const s32 cell = edge.mKind == EdgeKind::eRunJump && edge.mClear < 0 ? NodeAt(edge.mLandX, stood.mY, stood.mHalf) : -1;
    if (cell < 0 || cell == edge.mTo || cell == edge.mFrom || mNodes[static_cast<std::size_t>(cell)].mHazard || WalksThereToo(walks, edge.mFrom, cell))
    {
        return false;
    }
    // (the cells of the run-out, over the gap between two screens as he runs)
    for (s32 x = mNodes[static_cast<std::size_t>(cell)].mX; (stood.mX - x) * (edge.mLeft ? -1 : 1) > 0; x = StepX(x, edge.mLeft ? -1 : 1, stood.mHalf))
    {
        edge.mCost -= TurnsOfACell(stood.mHalf);
    }
    edge.mTo = cell;
    return true;
}

// A climb costs the turns it took him from where he faced the ledge (one from either side: the quicker), where it took him to the cell the map says
void NavGraph::PriceTheClimbs(std::vector<NavEdge>& edges) const
{
    std::map<std::tuple<s32, s32, EdgeKind>, std::map<bool, s32>> climbs;
    for (const MadeMove& move : mInput.mMade)
    {
        if (move.Lands() && (move.mKind == MadeMove::Kind::eUp || move.mKind == MadeMove::Kind::eDown))
        {
            climbs[std::make_tuple(NodeAt(move.mX, move.mY, move.mHalf), NodeAt(move.mToX, move.mToY, move.mToHalf), move.mKind == MadeMove::Kind::eUp ? EdgeKind::eHoistUp : EdgeKind::eHoistDown)][move.mLeft] = move.mTurns;
        }
    }
    for (NavEdge& edge : edges)
    {
        const auto made = climbs.find(std::make_tuple(edge.mFrom, edge.mTo, edge.mKind));
        if (made != climbs.end())
        {
            const auto quickest = std::min_element(made->second.begin(), made->second.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
            const auto facing = made->second.find(edge.mLeft);
            edge.mCost = SideOf(edge) < 0 || facing == made->second.end() ? quickest->second : facing->second;
            edge.mMeasured = true;
        }
    }
}

// Where a well leaves him, on his feet or with his hands on a ledge, is where the game saw him come to rest: for all that go into it, by a step or in a fall
void NavGraph::EndTheWellsWhereTheGameDid(std::vector<NavEdge>& edges) const
{
    std::map<std::pair<s32, bool>, const MadeMove*> outs; // (the well, whether its switch was on)
    for (const MadeMove& move : mInput.mMade)
    {
        const s32 from = move.mKind == MadeMove::Kind::eWell || move.mKind == MadeMove::Kind::eWellOn ? NodeAt(move.mX, move.mY, move.mHalf) : -1;
        const auto into = std::find_if(edges.begin(), edges.end(), [from](const NavEdge& e) { return from >= 0 && e.mKind == EdgeKind::eWell && e.mFrom == from; });
        if (into != edges.end() && move.Lands() && NodeAt(move.mToX, move.mToY, move.mToHalf) >= 0 && NodeAt(move.mToX, move.mToY, move.mToHalf) != from)
        {
            outs.insert({{into->mWell, move.mKind == MadeMove::Kind::eWellOn}, &move});
        }
    }
    const auto cell = [this](const MadeMove& move) { return NodeAt(move.mToX, move.mToY, move.mToHalf); };
    for (NavEdge& edge : edges)
    {
        const auto off = outs.find({edge.mWell, false});
        const auto on = outs.find({edge.mWell, true});
        // (one way whatever its switch says: only where it was so when the game went both)
        const bool alike = off != outs.end() && (on == outs.end() ? mInput.mFeatures[static_cast<std::size_t>(edge.mWell)].mSwitch <= 1 : cell(*off->second) == cell(*on->second));
        const auto out = edge.mWhen == 1 ? on : edge.mWhen == 0 || alike ? off : outs.end();
        if (edge.mWell >= 0 && out != outs.end() && cell(*out->second) != edge.mFrom)
        {
            edge.mTo = cell(*out->second);
            edge.mHung = out->second->mEnd == MadeMove::End::ePullsUp;
            edge.mCost = edge.mKind == EdgeKind::eWell ? out->second->mTurns : edge.mCost;
            edge.mMeasured = true;
        }
    }
}

// A turn round; and from two runs of another length what one cell takes him who runs on: the cells between them took the turns between them
void NavGraph::TakeThePaces()
{
    std::map<s32, s32> runs[2];
    for (const MadeMove& move : mInput.mMade)
    {
        const std::size_t half = move.mHalf ? 1 : 0;
        mTurnsRound[half] = mTurnsRound[half] == 0 && move.mKind == MadeMove::Kind::eTurn ? move.mTurns : mTurnsRound[half];
        if (move.mKind == MadeMove::Kind::eRun)
        {
            runs[half][std::abs(move.mTakeOff - move.mX) / GridStep(move.mHalf)] = move.mTurns;
        }
    }
    for (std::size_t half = 0; half < mTurnsOfACell.size(); half++)
    {
        const std::map<s32, s32>& ways = runs[half];
        mTurnsOfACell[half] = ways.size() > 1 ? (ways.rbegin()->second - ways.begin()->second) / (ways.rbegin()->first - ways.begin()->first) : 0;
    }
}

// A level may have the same floor twice: the game's moves from a cell of the one are the moves from the cell of the other at that place (from: the first edge of the game's)
void NavGraph::FromTheSameFloorTwice(std::vector<NavEdge>& edges, std::size_t from) const
{
    std::map<std::tuple<s32, s32, bool>, std::vector<s32>> cellsAt;
    for (std::size_t i = 0; i < mNodes.size(); i++)
    {
        cellsAt[std::make_tuple(mNodes[i].mX, mNodes[i].mY, mNodes[i].mHalf)].push_back(static_cast<s32>(i));
    }
    const std::size_t count = edges.size();
    for (std::size_t i = from; i < count; i++)
    {
        const NavNode& at = mNodes[static_cast<std::size_t>(edges[i].mFrom)];
        for (const s32 twin : at.mRide ? std::vector<s32>() : cellsAt[std::make_tuple(at.mX, at.mY, at.mHalf)])
        {
            if (twin != edges[i].mFrom && twin != edges[i].mTo && !mNodes[static_cast<std::size_t>(twin)].mRide)
            {
                edges.push_back(edges[i]);
                edges.back().mFrom = twin;
            }
        }
    }
}

// Where the game has made a hop, a fall or a running jump (MovesTable) its answer is the map's, and what the map reckoned of it goes
void NavGraph::TakeTheMovesTheGameMade(Making& making)
{
    mTurnsRound = {};
    mTurnsOfACell = {};
    if (!mInput.mMeasured)
    {
        return;
    }
    TakeThePaces();
    std::vector<NavEdge>& edges = making.mEdges;
    PriceTheClimbs(edges);
    EndTheWellsWhereTheGameDid(edges);
    const std::map<s32, std::vector<s32>> walks = WalksOf(edges);
    DropWhatTheGameHasTried(edges);
    // (from one cell to another by several run-ups: the one over the fewest mines that have to be gone first, and of those the one that took him the fewest turns)
    std::map<std::tuple<s32, s32, EdgeKind, How>, NavEdge> quickest;
    const auto isBetter = [](const NavEdge& a, const NavEdge& b) { return std::make_tuple(a.mMinesOnIt.size(), a.mCost) < std::make_tuple(b.mMinesOnIt.size(), b.mCost); };
    std::vector<NavEdge> comesDown;
    for (const MadeMove& move : mInput.mMade)
    {
        NavEdge edge;
        if (EdgeOfAMove(move, walks, edge))
        {
            const auto known = quickest.insert({std::make_tuple(edge.mFrom, edge.mTo, edge.mKind, HowOf(move)), edge});
            known.first->second = isBetter(edge, known.first->second) ? edge : known.first->second;
            comesDown.insert(comesDown.end(), EndsWhereHeComesDown(walks, edge) ? 1 : 0, edge);
        }
    }
    // (to a cell he has not been seen to stand in after a jump from there)
    std::for_each(comesDown.begin(), comesDown.end(), [&quickest](const NavEdge& at) { quickest.insert({std::make_tuple(at.mFrom, at.mTo, at.mKind, How::ePlain), at}); });
    std::transform(quickest.begin(), quickest.end(), std::back_inserter(edges), [](const auto& at) { return at.second; });
    FromTheSameFloorTwice(edges, edges.size() - quickest.size());
}

} // namespace Bot
