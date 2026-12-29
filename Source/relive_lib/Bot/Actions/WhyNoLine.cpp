#include "Use/Go.hpp"
#include "../Moves/Line.hpp"
#include "../Moves/PortalWay.hpp"
#include <algorithm>

// What the log says of a Go that has no line.
namespace BotCore {

// Why the map's way there is no line: the kinds of edge on it that no line holds, or that the map has no way at all (a mine cuts the floor)
static std::string WhatALineLacks(const WorldView& view, Cell from, const std::vector<Cell>& cells)
{
    const Bot::NavGraph& map = view.Map();
    std::vector<s32> edges;
    const bool any = map.FindPath(from, [&cells](s32 node) { return std::find(cells.begin(), cells.end(), node) != cells.end(); }, nullptr, edges);
    if (!any)
    {
        return "the map has no way there by any kind of edge";
    }
    std::string out = "the map's way needs:";
    for (const s32 at : edges)
    {
        const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(at)];
        // (or the beast, where it does not come to him)
        if (!EdgeInLines(edge) || (edge.mKind == Bot::EdgeKind::eMount && !view.TheBeast().ComesTo(map, edge.mFrom)))
        {
            const Bot::NavNode& node = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
            out += std::string(" ") + Bot::EdgeKindName(edge.mKind) + " at " + std::to_string(node.mX) + "," + std::to_string(node.mY);
        }
        else if (edge.mKind == Bot::EdgeKind::ePortal && !PortalWay::Taken(map, edge))
        {
            const Bot::NavNode& node = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
            out += " a portal at " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " with no cell to hop from (a mine lies there, or the doves mind him)";
        }
    }
    return out;
}

std::string Go::WhyNoLine(const WorldView& view) const
{
    const std::vector<Cell> cells = view.CellsOf(mPlace);
    const Cell from = view.CellOf(mWho);
    std::string out = std::to_string(cells.size()) + " cells in the place, none with a way from here; cells:";
    for (std::size_t i = 0; i < cells.size() && i < 6; i++) // search: the first few are enough to see where they are
    {
        const Bot::NavNode& n = view.Map().Nodes()[static_cast<std::size_t>(cells[i])];
        out += " " + std::to_string(cells[i]) + "@" + std::to_string(n.mX) + "," + std::to_string(n.mY);
    }
    if (from < 0)
    {
        return out + "; he is in no cell of the map";
    }
    const Bot::NavNode& here = view.Map().Nodes()[static_cast<std::size_t>(from)];
    const std::string beast = view.TheBeast().mCell < 0 ? "" : "; the beast stands in cell " + std::to_string(view.TheBeast().mCell);
    return out + "; he is at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + (here.mRide ? " riding" : "") + beast + "; " + WhatALineLacks(view, from, cells);
}

} // namespace BotCore
