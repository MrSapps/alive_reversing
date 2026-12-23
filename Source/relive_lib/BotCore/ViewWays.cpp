#include "View.hpp"
#include "Line.hpp"
#include "PortalWay.hpp"
#include "../Bot/World.hpp"
#include "../Collisions.hpp"
#include <algorithm>
#include <set>

// The map's ways from cell to cell as a line can take them: their order, never whether they are safe (the game says that).
namespace BotCore {

// The things of the path that are gone (a mine that went off): the world gives each as a switch of its own (NavFeature::mSwitch)
void View::NoteWhatIsGone(const Bot::World& world)
{
    for (const Bot::NavEdge& edge : mMap.Edges())
    {
        if (edge.mClear >= 0 && world.Switch(mMap.Input().mFeatures[static_cast<std::size_t>(edge.mClear)].mSwitch) != 0)
        {
            mGoneFeatures.insert(edge.mClear);
        }
    }
}

// The way over the kinds of edge a line can hold; an edge of another kind is a cost no way may reach
static const s32 kNoLine = 100000; // search: a cost no way may reach
// Over a thing that has to be gone first (NavEdge::mClear: a mine in the cell) while it is there: after every way round it. Only the order: the game refuses
static const s32 kThroughAThing = 5000; // search: many times a walk

// A roll where he can stand and walk between the same two cells is no way he needs: a roll is only for where he can not stand
// A wall stands between where he falls from and the cell the map has him land in: he comes down on this side of it
static bool FallsBeforeAWall(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const auto stands = [&](const Bot::NavLine& l) {
        const eLineTypes type = static_cast<eLineTypes>(l.mType);
        const bool wall = to.mHalf ? type == eLineTypes::eBackgroundWallLeft_5 || type == eLineTypes::eBackgroundWallRight_6 : type == eLineTypes::eWallLeft_1 || type == eLineTypes::eWallRight_2;
        return wall && std::min(from.mX, to.mX) < l.mX1 && l.mX1 < std::max(from.mX, to.mX) && std::min(l.mY1, l.mY2) < to.mY && to.mY <= std::max(l.mY1, l.mY2);
    };
    return edge.mKind == Bot::EdgeKind::eFall && std::any_of(map.Input().mLines.begin(), map.Input().mLines.end(), stands);
}

Bot::NavGraph::EdgeCost View::LineCost() const
{
    const Bot::NavGraph& map = mMap;
    std::set<std::pair<s32, s32>> walks;
    for (const Bot::NavEdge& edge : map.Edges())
    {
        if (edge.mKind == Bot::EdgeKind::eWalk)
        {
            walks.insert({edge.mFrom, edge.mTo});
        }
    }
    return [walks, &map, gone = mGoneFeatures](const Bot::NavEdge& edge) {
        if (edge.mKind == Bot::EdgeKind::ePortal && !PortalWay::Taken(map, edge))
        {
            return kNoLine;
        }
        if (edge.mKind == Bot::EdgeKind::eRoll && walks.count({edge.mFrom, edge.mTo}) != 0)
        {
            return kNoLine;
        }
        const bool through = (edge.mClear >= 0 && gone.count(edge.mClear) == 0) || FallsBeforeAWall(map, edge);
        return EdgeKindInLines(edge.mKind) ? edge.mCost + (through ? kThroughAThing : 0) : kNoLine;
    };
}

s32 View::WalkFrames(Cell from, Cell to) const
{
    s32 total = 0;
    std::vector<s32> edges;
    return mMap.FindPath(from, to, LineCost(), edges, &total) && total < kNoLine ? total : -1;
}

std::vector<s32> View::WayEdges(Cell from, Cell to) const
{
    std::vector<s32> edges;
    s32 total = 0;
    if (!mMap.FindPath(from, to, LineCost(), edges, &total) || total >= kNoLine)
    {
        edges.clear();
    }
    return edges;
}

} // namespace BotCore
