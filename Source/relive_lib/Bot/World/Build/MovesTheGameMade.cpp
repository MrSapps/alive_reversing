#include "../NavGraphHelpers.hpp"
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <set>
#include <tuple>

namespace Bot {

// What the probe does not try (MoveProbe): what hangs on the state the path is in, for it was measured with every lift at its first stop, every trap door and
// every well as the path begins: a way through a well, on to or off a lift or a trap door; one rolled into; and a hop that catches a ledge and lets it go
static bool IsNotTried(const NavEdge& edge, const std::vector<NavNode>& nodes)
{
    const auto moves = [&nodes](s32 cell) { return nodes[static_cast<std::size_t>(cell)].mLiftStop >= 0 || nodes[static_cast<std::size_t>(cell)].mTrapDoor >= 0; };
    return edge.mWell >= 0 || edge.mOnTrap >= 0 || edge.mShaft >= 0 || edge.mCrouched || (edge.mKind == EdgeKind::eHop && edge.mHung) || moves(edge.mFrom) || moves(edge.mTo);
}

static const s32 kNothingClearsIt = -2; // packing: no feature has it

s32 NavEdge::MinesBeside(const std::vector<s32>& gone) const
{
    const auto lies = [&](s32 mine) { return mine != mClear && std::find(gone.begin(), gone.end(), mine) == gone.end(); };
    return static_cast<s32>(std::count_if(mMinesOnIt.begin(), mMinesOnIt.end(), lies));
}

static EdgeKind KindOf(const MadeMove& move)
{
    return move.mKind == MadeMove::Kind::eHop ? EdgeKind::eHop : move.mKind == MadeMove::Kind::eStepOff ? EdgeKind::eFall : EdgeKind::eRunJump;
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

// A door or an electric wall between the two cells can be shut by a plate that lies between them too: walked along that floor he steps on it, and what he wants open may be shut
// as he comes to it. A jump over the plate is another way than the walk. (A plate that only opens it is one to step on)
bool NavGraph::JumpsAPlateOfItsBarrier(const NavNode& from, const NavNode& to) const
{
    const s32 barrier = BarrierBetween(from.mX, to.mX, from.mY, from.mHalf);
    const s32 switchId = barrier < 0 ? 0 : mInput.mFeatures[static_cast<std::size_t>(barrier)].mSwitch;
    const s32 opens = barrier >= 0 && mInput.mFeatures[static_cast<std::size_t>(barrier)].mStartClosed ? 0 : 1; // (what the plate does with its switch, as in Condition)
    return switchId > 1 && std::any_of(mInput.mFeatures.begin(), mInput.mFeatures.end(), [&](const NavFeature& plate) {
        const s32 x = (plate.mX1 + plate.mX2) / 2;
        return plate.mKind == FeatureKind::ePlate && plate.mSwitch == switchId && plate.mA != opens && OnPlate(plate, x, from) && std::min(from.mX, to.mX) < plate.mX1 && plate.mX2 < std::max(from.mX, to.mX);
    });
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

// A hop, a fall or a running jump the map reckons that the game has made from that cell: the game's word stands, wherever it took him (not where he
// came down on a floor the map has no cell of: there it can not say where that is)
void NavGraph::DropWhatTheGameHasTried(std::vector<NavEdge>& edges) const
{
    std::set<std::tuple<s32, EdgeKind, bool, s32>> tried;
    for (const MadeMove& move : mInput.mMade)
    {
        std::vector<s32> mines;
        if (RunOutIsFloor(move, mines) && move.Crosses() && move.mEnd != MadeMove::End::eNotSeen && (!move.Lands() || NodeAt(move.mToX, move.mToY, move.mToHalf) >= 0))
        {
            tried.insert(std::make_tuple(NodeAt(move.mX, move.mY, move.mHalf), KindOf(move), move.mLeft, move.mKind == MadeMove::Kind::eRunJump ? move.mTakeOff : 0));
        }
    }
    const auto isTried = [&](const NavEdge& e) { return !IsNotTried(e, mNodes) && tried.count(std::make_tuple(e.mFrom, e.mKind, e.mLeft, e.mKind == EdgeKind::eRunJump ? e.mX : 0)) != 0; };
    edges.erase(std::remove_if(edges.begin(), edges.end(), isTried), edges.end());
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
    const MadeMove* longest = nullptr;
    for (const MadeMove& move : moves)
    {
        const bool same = move.mKind == MadeMove::Kind::eRunJump && jump.mKind == move.mKind && move.mEnd != MadeMove::End::eNotSeen && move.mTakeOff == jump.mTakeOff && move.mY == jump.mY && move.mHalf == jump.mHalf && move.mLeft == jump.mLeft && !BeganUnderALowCeiling(map, move);
        longest = same && (!longest || runUp(move) > runUp(*longest)) ? &move : longest;
    }
    return longest;
}

// The edge of a move that took him to another cell, priced by the turns it took him. False: he need not, or can not, go that way by it
bool NavGraph::EdgeOfAMove(const MadeMove& move, const std::map<s32, std::vector<s32>>& walks, NavEdge& edge) const
{
    edge.mFrom = NodeAt(move.mX, move.mY, move.mHalf);
    edge.mTo = move.Lands() ? NodeAt(move.mToX, move.mToY, move.mToHalf) : -1;
    if (!move.Crosses() || edge.mFrom < 0 || edge.mTo < 0 || edge.mFrom == edge.mTo || BeganUnderALowCeiling(*this, move))
    {
        return false;
    }
    const NavNode& from = mNodes[static_cast<std::size_t>(edge.mFrom)];
    const NavNode& to = mNodes[static_cast<std::size_t>(edge.mTo)];
    if (WalksThereToo(walks, edge.mFrom, edge.mTo) && !JumpsAPlateOfItsBarrier(from, to))
    {
        return false;
    }
    const bool pullsUp = move.mEnd == MadeMove::End::ePullsUp;
    edge.mKind = KindOf(move);
    edge.mLeft = move.mLeft;
    edge.mCost = move.mTurns;
    edge.mMeasured = true;
    edge.mLandX = move.mLandX;
    edge.mX = edge.mKind == EdgeKind::eRunJump ? move.mTakeOff : 0;
    edge.mHung = edge.mKind == EdgeKind::eFall && pullsUp;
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
    std::map<std::tuple<s32, s32, EdgeKind>, NavEdge> quickest;
    const auto isBetter = [](const NavEdge& a, const NavEdge& b) { return std::make_tuple(a.mMinesOnIt.size(), a.mCost) < std::make_tuple(b.mMinesOnIt.size(), b.mCost); };
    std::vector<NavEdge> comesDown;
    for (const MadeMove& move : mInput.mMade)
    {
        NavEdge edge;
        if (EdgeOfAMove(move, walks, edge))
        {
            const auto known = quickest.insert({std::make_tuple(edge.mFrom, edge.mTo, edge.mKind), edge});
            known.first->second = isBetter(edge, known.first->second) ? edge : known.first->second;
            comesDown.insert(comesDown.end(), EndsWhereHeComesDown(walks, edge) ? 1 : 0, edge);
        }
    }
    // (to a cell he has not been seen to stand in after a jump from there)
    std::for_each(comesDown.begin(), comesDown.end(), [&quickest](const NavEdge& at) { quickest.insert({std::make_tuple(at.mFrom, at.mTo, at.mKind), at}); });
    std::transform(quickest.begin(), quickest.end(), std::back_inserter(edges), [](const auto& at) { return at.second; });
}

} // namespace Bot
