#include "OrderLift.hpp"
#include <set>

namespace BotCore {

static const std::size_t kCells = 3; // search: cells it speaks from

// The cells of the platform at the stop of its middle cell, but that one: there the Slig has to stand
std::vector<Cell> OrderLift::Platform(const WorldView& view, Cell on)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        if (!nodes[i].mRide && nodes[i].mLiftStop >= 0 && nodes[i].mLiftStop == nodes[static_cast<std::size_t>(on)].mLiftStop && static_cast<Cell>(i) != on)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

Lines OrderLift::InputToPerform(const WorldView& view) const
{
    const Cell on = view.Map().Edges()[static_cast<std::size_t>(mRide)].mFrom;
    const std::vector<Cell> platform = CellOf(Now(view)) < 0 ? std::vector<Cell>() : Platform(view, on);
    const bool there = CellOf(Now(view)) == on;
    Lines lines;
    for (const GlukkonWays::Way& way : GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).Nearest(platform, kCells))
    {
        for (const bool comes : {false, true})
        {
            // (one that has come up with it on the lift before is only told to send it)
            if (view.AreTrue(way.mNeeds) && (comes || there))
            {
                Line line = CallIt(view, way, SligOnItsLift(mSlig.mId), comes);
                line.insert(line.end(), {GlukkonPilot::Say(GlukkonWord::eDoIt), Step::Until(LiftsRest(false)), Step::Until(GlukkonOn(mGlukkon.mId, mFloor)), Step::Until(LiftsRest())});
                lines.push_back(line);
            }
        }
    }
    return lines;
}

void OrderLift::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Bot::NavEdge>& edges = view.Map().Edges();
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        const GlukkonWays ways(view, glukkon.mId, glukkon.mCell);
        std::set<std::pair<s32, s32>> rides; // from which stop to which: the map has a ride for each cell of the platform
        for (std::size_t i = 0; i < edges.size(); i++)
        {
            const Bot::NavNode& from = nodes[static_cast<std::size_t>(edges[i].mFrom)];
            const Bot::NavNode& to = nodes[static_cast<std::size_t>(edges[i].mTo)];
            if (edges[i].mKind != Bot::EdgeKind::eLift || from.mRide || !rides.insert({from.mLiftStop, to.mLiftStop}).second)
            {
                continue;
            }
            const GlukkonWays::Way way = ways.To(Platform(view, edges[i].mFrom));
            for (const Sligger& slig : way.mEnd >= 0 ? view.Sligs() : std::vector<Sligger>())
            {
                if (Hears(slig) && view.ByWalksAlone(CellOf(slig), edges[i].mFrom))
                {
                    offers.Add<OrderLift>(glukkon, slig, static_cast<s32>(i), view.Glukkons().FloorOf(edges[i].mTo), way);
                }
            }
        }
    }
}

} // namespace BotCore
