#include "Sting.hpp"
#include "PullLever.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

Facts Sting::Changes() const
{
    Facts changes;
    std::transform(mHoneys.begin(), mHoneys.end(), std::back_inserter(changes), [](u32 honey) { return Changed(honey); });
    return changes;
}

// To the beast, and past it to either end of the floor it stands on: the bees take who is in their way
Lines Sting::Do(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    const Cell beast = view.TheBeast().mCell;
    if (here < 0 || beast < 0)
    {
        return {}; // (he rides it still, or it is not here)
    }
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& eats = nodes[static_cast<std::size_t>(beast)];
    std::vector<Cell> to = {beast, beast, beast};
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        if (nodes[i].mLine == eats.mLine && nodes[i].mHalf == eats.mHalf && !nodes[i].mRide && !nodes[i].mHazard)
        {
            to[1] = nodes[i].mX < nodes[static_cast<std::size_t>(to[1])].mX ? static_cast<Cell>(i) : to[1];
            to[2] = nodes[i].mX > nodes[static_cast<std::size_t>(to[2])].mX ? static_cast<Cell>(i) : to[2];
        }
    }
    Lines lines;
    for (const Cell cell : to)
    {
        const Line way = WayLine(view.Map(), view.WayEdges(here, cell, true), Bot::Gait::eRun);
        for (Line line : way.empty() ? Lines() : PullLever(Who::Abe(), mLever).Do(view))
        {
            line.insert(line.end(), way.begin(), way.end());
            line.push_back(Step::Until(BeastBy()));
            lines.push_back(line);
        }
    }
    return lines;
}

void Sting::Find(const View& view, Offers& offers)
{
    for (const Lever& lever : view.Levers())
    {
        if (lever.mBees && !view.TheBeast().mHoneys.empty())
        {
            offers.Add<Sting>(lever, view.TheBeast().mHoneys);
        }
    }
}

} // namespace BotCore
