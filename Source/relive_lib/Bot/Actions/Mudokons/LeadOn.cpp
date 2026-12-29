#include "LeadOn.hpp"
#include "Lead.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <set>

namespace BotCore {

static const std::size_t kCellsTried = 3; // search: to how many cells of that screen he leads it, the nearest to the end of the floor first

Facts LeadOn::Preconditions() const
{
    return {In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens(), StandsOn(mMud, mDrop.mFrom)};
}

// Where he is no more: every place that has none of the cells beyond the edge (he is on their screen)
Facts LeadOn::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom({PlaceKind::eBeyond, mNumber}))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

Lines LeadOn::InputToPerform(const WorldView& view) const
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const s32 edge = nodes[static_cast<std::size_t>(mDrop.mEdge)].mX;
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        if (!nodes[i].mRide && !nodes[i].mHazard && view.StretchOf(cell) == mDrop.mFrom && view.ScreenOfCell(cell) == view.ScreenOfCell(mDrop.mEdge) && view.WalkFrames(view.CellOf(Who::Abe()), cell) >= 0)
        {
            cells.push_back(cell);
        }
    }
    std::stable_sort(cells.begin(), cells.end(), [&](Cell a, Cell b) { return std::abs(nodes[static_cast<std::size_t>(a)].mX - edge) < std::abs(nodes[static_cast<std::size_t>(b)].mX - edge); });
    cells.resize(std::min(cells.size(), kCellsTried));
    Lines lines;
    for (const Cell cell : cells)
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            Line line = Lead::WithHim(view, mMud, cell, gait, true);
            line.push_back(Step::Until(WaitsOnScreen(mMud, mScreen))); // (it has come to a stop by him, not where it was called)
            lines.push_back(line);
        }
    }
    return lines;
}

std::string LeadOn::Text() const
{
    return "Lead Mudokon#" + std::to_string(mMud) + " on to edge#" + std::to_string(mNumber);
}

void LeadOn::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        if (!mud.mAlive || mud.mRescuedNow || mud.mWalksOn || mud.mCell < 0)
        {
            continue;
        }
        for (std::size_t i = 0; i < view.DropsOfPath().size(); i++)
        {
            const Drop& drop = view.DropsOfPath()[i];
            if (drop.mEdge >= 0 && drop.mFrom == view.StretchOf(mud.mCell) && view.ScreenOfCell(drop.mEdge) != view.ScreenOfCell(mud.mCell))
            {
                offers.Add<LeadOn>(mud.mId, static_cast<u32>(i), drop, view.ScreenOfCell(drop.mEdge));
            }
        }
    }
}

bool Halt::HasTo(const WorldView& view, u32 number)
{
    const Cell edge = view.DropsOfPath()[number].mEdge;
    std::vector<s32> way;
    for (const Cell cell : view.CellsOf({PlaceKind::eBeyond, number}))
    {
        way = way.empty() ? view.WayEdges(edge, cell) : way;
    }
    return std::any_of(way.begin(), way.end(), [&](s32 at) { return view.ScreenOfCell(view.Map().Edges()[static_cast<std::size_t>(at)].mTo) != view.ScreenOfCell(edge); });
}

Lines Halt::InputToPerform(const WorldView&) const
{
    return {{Step::SayTo(Speak::eWait, mMud), Step::Until(Fact{Following(mMud).mKey, 0}), Step::Until(NobodyListens())}};
}

void Halt::Find(const WorldView& view, PossibleActions& offers)
{
    std::set<s32> screens;
    for (std::size_t i = 0; i < view.DropsOfPath().size(); i++)
    {
        if (view.DropsOfPath()[i].mEdge >= 0 && HasTo(view, static_cast<u32>(i)))
        {
            screens.insert(view.ScreenOfCell(view.DropsOfPath()[i].mEdge));
        }
    }
    for (const Mudokon& mud : view.Mudokons())
    {
        for (const s32 screen : mud.mAlive && !mud.mRescuedNow ? screens : std::set<s32>())
        {
            offers.Add<Halt>(mud.mId, screen);
        }
    }
}

} // namespace BotCore
