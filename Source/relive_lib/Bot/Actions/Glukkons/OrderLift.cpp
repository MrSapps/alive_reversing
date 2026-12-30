#include "OrderLift.hpp"
#include <algorithm>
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
    // (first past the middle, seen from the Slig: it stops a cell short of who it follows)
    std::vector<GlukkonWays::Way> ways = GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).Nearest(platform, kCells);
    std::stable_partition(ways.begin(), ways.end(), [&](const GlukkonWays::Way& way) { return (XOf(view, way.mEnd) > XOf(view, on)) == (XOf(view, CellOf(Now(view))) < XOf(view, on)); });
    for (const GlukkonWays::Way& way : ways)
    {
        for (const bool comes : {false, true})
        {
            // (one that has come up with it on the lift before is only told to send it)
            if (view.AreTrue(way.mNeeds) && (comes || there))
            {
                const Fact stands = At(Who::Slig(mSlig.mId), on); // (on this lift: it may stand on the one it came by)
                const Line leads = comes ? LeadIt(view, way, stands) : Line();
                Line line = leads.empty() ? CallIt(view, way, stands, comes) : leads;
                line.insert(line.end(), {Step::Face(XOf(view, on) < XOf(view, way.mEnd)), Step::Until(SligOnItsLift(mSlig.mId)), GlukkonPilot::Say(GlukkonWord::eDoIt), Step::Until(LiftsRest(false)), Step::Until(GlukkonOn(mGlukkon.mId, mFloor)), Step::Until(LiftsRest()), Step::Until(IsOn(mSlig.mId, mFloor))});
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
    const std::vector<Stand> stands = StandsOf(view);
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        std::set<std::pair<s32, s32>> rides; // from which stop to which: the map has a ride for each cell of the platform
        for (std::size_t i = 0; i < edges.size(); i++)
        {
            const Bot::NavNode& from = nodes[static_cast<std::size_t>(edges[i].mFrom)];
            const Bot::NavNode& to = nodes[static_cast<std::size_t>(edges[i].mTo)];
            if (edges[i].mKind != Bot::EdgeKind::eLift || from.mRide || !rides.insert({from.mLiftStop, to.mLiftStop}).second)
            {
                continue;
            }
            for (const Stand& slig : stands)
            {
                const bool level = view.Glukkons().FloorOf(CellOf(slig.mSlig)) == view.Glukkons().FloorOf(edges[i].mFrom);
                const GlukkonWays::Way way = level ? WayFrom(view, glukkon, slig, Platform(view, edges[i].mFrom)) : GlukkonWays::Way();
                if (way.mEnd >= 0)
                {
                    offers.Add<OrderLift>(glukkon, slig, static_cast<s32>(i), view.Glukkons().FloorOf(edges[i].mTo), way);
                }
            }
        }
    }
}

} // namespace BotCore
