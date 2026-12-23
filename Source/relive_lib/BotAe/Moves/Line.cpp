#include "Line.hpp"

namespace BotAe {

// Which kinds a line can hold. A kind goes in when the steps it sends are in AppendEdge and its suite has passed.
bool RestLine::Askable(EdgeKind /*kind*/)
{
    return false;
}

// The steps of one edge, as the step functions send them (none yet: nothing is askable)
static bool AppendEdge(const NavEdge& edge, RestLine& line)
{
    return RestLine::Askable(edge.mKind) && !line.mSteps.empty();
}

// A cell he can stand on safe: hidden, or no threat reaches it
static bool IsRest(const WorldView& view, s32 cell)
{
    const NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(cell)];
    return node.mHidden || node.mHiddenStill || !view.ThreatsAt(cell).Any();
}

RestLine RestLine::ToNextRest(const WorldView& view, const std::vector<s32>& path, std::size_t first)
{
    RestLine line;
    const NavGraph& nav = view.Map();
    line.mAskable = first < path.size();
    for (std::size_t i = first; i < path.size(); i++)
    {
        const NavEdge& edge = nav.Edges()[static_cast<std::size_t>(path[i])];
        if (line.mCells.empty())
        {
            line.mCells.push_back(edge.mFrom);
        }
        line.mCells.push_back(edge.mTo);
        line.mAskable = line.mAskable && AppendEdge(edge, line);
        if (IsRest(view, edge.mTo))
        {
            line.mRest = edge.mTo;
            break;
        }
    }
    if (line.mRest >= 0)
    {
        const NavNode& rest = nav.Nodes()[static_cast<std::size_t>(line.mRest)];
        line.mGoal.mKind = Goal::Kind::eAtRestAt;
        line.mGoal.mX = rest.mX;
        line.mGoal.mY = rest.mY;
        line.mGoal.mYTol = 10;
    }
    return line;
}

bool RestLine::ThreatenedOn(const WorldView& view) const
{
    for (const s32 cell : mCells)
    {
        if (view.ThreatsAt(cell).Any())
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
