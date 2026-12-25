#include "PortalWay.hpp"
#include "ViewPlaces.hpp"
#include <algorithm>

// Where a way out of the path is taken from
namespace BotCore {

// Where he stands to leave: at a door its own cell. An exit that is walked through takes him while he is still walking to a cell inside it, so nobody ever
// stands there: it is the nearest cell on each side of it, on its floor (its own cell if the floor has no other)
static std::vector<Cell> ExitCells(const Bot::NavGraph& map, std::size_t index)
{
    const Bot::NavExit& exit = map.Exits()[index];
    const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
    const auto& nodes = map.Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(exit.mNode)];
    if (way.mKind == Bot::FeatureKind::ePortal)
    {
        return PortalWay::CellsToLeaveFrom(map, static_cast<s32>(index));
    }
    if (way.mKind != Bot::FeatureKind::ePathExit)
    {
        return {exit.mNode};
    }
    Cell before = -1;
    Cell after = -1;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Bot::NavNode& node = nodes[i];
        if (node.mLine != at.mLine || node.mHalf != at.mHalf || node.mRide != at.mRide || static_cast<Cell>(i) == exit.mNode)
        {
            continue;
        }
        if (node.mX < std::min(way.mX1, at.mX) && (before < 0 || node.mX > nodes[static_cast<std::size_t>(before)].mX))
        {
            before = static_cast<Cell>(i);
        }
        if (node.mX > std::max(way.mX2, at.mX) && (after < 0 || node.mX < nodes[static_cast<std::size_t>(after)].mX))
        {
            after = static_cast<Cell>(i);
        }
    }
    std::vector<Cell> cells;
    for (const Cell cell : {before, after})
    {
        if (cell >= 0)
        {
            cells.push_back(cell);
        }
    }
    return cells.empty() ? std::vector<Cell>{exit.mNode} : cells;
}

// An exit that is walked through is ridden through too (the map has it again for the riding cells): its place is both, and the beast comes along
std::vector<Cell> CellsOfAnExit(const Bot::NavGraph& map, std::size_t index)
{
    const Bot::NavExit& exit = map.Exits()[index];
    std::vector<Cell> cells = ExitCells(map, index);
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        const Bot::NavExit& other = map.Exits()[i];
        if (other.mFeature == exit.mFeature && other.mNode >= 0 && other.mNode != exit.mNode && map.Nodes()[static_cast<std::size_t>(other.mNode)].mRide)
        {
            const std::vector<Cell> ridden = ExitCells(map, i);
            cells.insert(cells.end(), ridden.begin(), ridden.end());
        }
    }
    return cells;
}

} // namespace BotCore
