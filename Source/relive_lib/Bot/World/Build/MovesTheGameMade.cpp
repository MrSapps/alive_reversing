#include "../NavGraphHelpers.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>

namespace Bot {

// What hangs on the state the path is in is not in the table, which was made with every lift at its first stop, every trap door and every well as the path
// begins: a way through a well, on to or off a lift or a trap door, and one rolled into are still the map's own
static bool HangsOnAState(const NavEdge& edge, const std::vector<NavNode>& nodes)
{
    const auto moves = [&nodes](s32 cell) { return nodes[static_cast<std::size_t>(cell)].mLiftStop >= 0 || nodes[static_cast<std::size_t>(cell)].mTrapDoor >= 0; };
    return edge.mWell >= 0 || edge.mOnTrap >= 0 || edge.mShaft >= 0 || edge.mCrouched || moves(edge.mFrom) || moves(edge.mTo);
}

static bool IsAJumpOrAFall(EdgeKind kind)
{
    return kind == EdgeKind::eHop || kind == EdgeKind::eFall || kind == EdgeKind::eRunJump;
}

// The order he tries them in, not how long they take: a hop before a running jump, one that ends with his hands on a ledge after one that ends on his feet, and
// one from hardly any run last of all
static s32 CostOfAMove(const MadeMove& move, s32 cell)
{
    static const s32 kHangs = 150;  // search: more than two running jumps
    static const s32 kDropsPer = 4; // search: a fall costs its height by this
    switch (move.mKind)
    {
        case MadeMove::Kind::eHop:
            return kHopCost + (move.mPullsUp ? kHangs / 2 : 0) + std::max(0, move.mToY - move.mY) / kDropsPer;
        case MadeMove::Kind::eStepOff:
            return 20 + std::max(0, move.mToY - move.mY) / kDropsPer; // search: about three cells of a walk
        case MadeMove::Kind::eRunJump:
            return (std::abs(move.mTakeOff - move.mX) < 2 * cell ? NavGraph::kStandJumpCost : kRunJumpCost) + (move.mPullsUp ? kHangs : 0) + std::max(0, move.mToY - move.mY) / kDropsPer;
    }
    return 0;
}

// The cells he walks to from each, a step of the map's walks at a time
static std::map<s32, std::vector<s32>> WalksOf(const std::vector<NavEdge>& edges)
{
    std::map<s32, std::vector<s32>> walks;
    for (const NavEdge& edge : edges)
    {
        if (edge.mKind == EdgeKind::eWalk && edge.mFeature < 0)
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

// The first thing that lies in the cells he runs over to his take-off (the path was measured without them): the feature that has to be gone first, -1 none.
// False: one that can not be got rid of
bool NavGraph::RunUpIsFree(const NavEdge& jump, s32& clear) const
{
    const NavNode& from = mNodes[static_cast<std::size_t>(jump.mFrom)];
    const s32 step = GridStep(from.mHalf) * (jump.mLeft ? -1 : 1);
    clear = -1;
    for (s32 x = from.mX + step; (jump.mX - x) * step >= 0; x += step)
    {
        const s32 cell = NodeOnLine(from.mLine, x);
        const NavNode* node = cell >= 0 ? &mNodes[static_cast<std::size_t>(cell)] : nullptr;
        if (node && node->mHazard && std::abs(node->mX - x) * 2 <= std::abs(step))
        {
            clear = node->mClear;
            return clear >= 0;
        }
    }
    return true;
}

// The hops, the falls and the running jumps of a path are those the game made there (MovesTable), in the place of the ones reckoned from its lines
void NavGraph::TakeTheMovesTheGameMade(Making& making)
{
    if (!mInput.mMeasured)
    {
        return;
    }
    static const s32 kOnlyTheGameKnows = 300; // search: after the ways there were
    std::vector<NavEdge>& edges = making.mEdges;
    // (what the map reckons is asked for the order only: a jump it would have made too comes before one only the game knows of)
    std::set<std::tuple<s32, s32, EdgeKind, bool>> reckoned;
    const auto jumpOf = [this](const NavEdge& e) { return std::make_tuple(mNodes[static_cast<std::size_t>(e.mFrom)].mLine, mNodes[static_cast<std::size_t>(e.mTo)].mLine, e.mKind, e.mLeft); };
    for (const NavEdge& edge : edges)
    {
        reckoned.insert(jumpOf(edge));
    }
    edges.erase(std::remove_if(edges.begin(), edges.end(), [this](const NavEdge& edge) { return IsAJumpOrAFall(edge.mKind) && !HangsOnAState(edge, mNodes); }), edges.end());
    const std::map<s32, std::vector<s32>> walks = WalksOf(edges);
    std::map<std::tuple<s32, s32, EdgeKind, bool>, std::size_t> cheapest;
    for (const MadeMove& move : mInput.mMade)
    {
        const s32 from = NodeAt(move.mX, move.mY, move.mHalf);
        const s32 to = NodeAt(move.mToX, move.mToY, move.mToHalf);
        if (from < 0 || to < 0 || from == to || WalksThereToo(walks, from, to))
        {
            continue;
        }
        const NavNode& a = mNodes[static_cast<std::size_t>(from)];
        const NavNode& b = mNodes[static_cast<std::size_t>(to)];
        const EdgeKind kind = move.mKind == MadeMove::Kind::eHop ? EdgeKind::eHop : move.mKind == MadeMove::Kind::eStepOff ? EdgeKind::eFall : EdgeKind::eRunJump;
        const std::size_t before = edges.size();
        AddEdge(edges, from, to, kind, CostOfAMove(move, NavGraph::GridStep(move.mHalf)), BarrierBetween(a.mX, b.mX, a.mY, a.mHalf), move.mLeft);
        if (edges.size() == before)
        {
            continue;
        }
        NavEdge& edge = edges.back();
        edge.mX = kind == EdgeKind::eRunJump ? move.mTakeOff : 0;
        edge.mHung = kind == EdgeKind::eFall && move.mPullsUp;
        if (HangsOnAState(edge, mNodes) || (kind == EdgeKind::eRunJump && !RunUpIsFree(edge, edge.mRunUpClear)))
        {
            edges.pop_back(); // (as the path stood then: the map's own has its condition)
            continue;
        }
        edge.mCost += reckoned.count(jumpOf(edge)) != 0 ? 0 : kOnlyTheGameKnows;
        // (of several from one cell to one floor the first in the order: the others are the same jump begun or ended a cell off)
        const auto best = cheapest.insert({std::make_tuple(from, b.mLine, kind, move.mLeft), before});
        if (!best.second)
        {
            NavEdge& known = edges[best.first->second];
            known = edge.mCost < known.mCost ? edge : known;
            edges.pop_back();
        }
    }
}

} // namespace Bot
