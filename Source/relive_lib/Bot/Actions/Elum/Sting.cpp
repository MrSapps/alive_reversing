#include "Sting.hpp"
#include "../Use/PullLever.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

Facts Sting::ExpectedResult() const
{
    Facts changes;
    std::transform(mHoneys.begin(), mHoneys.end(), std::back_inserter(changes), [](const Beast::Honey& honey) { return Changed(honey.mId); });
    return changes;
}

// With bees by him who stands only struggles (Oddysee's Abe::Motion_140_BeesStruggling): a hop, which is from a stand to a stand, is what he does when there is no other way
static Line WithoutAStop(const WorldView& view, Cell here, Cell to)
{
    const std::vector<s32> known = view.DearEdges();
    std::vector<s32> dear = known;
    for (std::size_t i = 0; i < view.Map().Edges().size(); i++)
    {
        view.Map().Edges()[i].mKind == Bot::EdgeKind::eHop ? dear.push_back(static_cast<s32>(i)) : void();
    }
    view.SetDearEdges(dear);
    const Line way = WayLine(view.Map(), view.WayEdges(here, to, true), Bot::Gait::eRun);
    view.SetDearEdges(known);
    return way;
}

// To the beast, and past it to either end of the floor it stands on: the bees take who is in their way
Lines Sting::InputToPerform(const WorldView& view) const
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
        const Line way = WithoutAStop(view, here, cell);
        for (Line line : way.empty() ? Lines() : PullLever(Who::Abe(), mLever).InputToPerform(view))
        {
            line.insert(line.end(), way.begin(), way.end());
            line.insert(line.end(), {Step::Until(BeastFreed()), Step::Until(NoBees())});
            lines.push_back(line);
        }
    }
    return lines;
}

// The ridden way to the honey, up to where it comes onto its screen: from there on the beast goes by itself. Up a lift it comes with him, and he does not get on again
Lines Bait::InputToPerform(const WorldView& view) const
{
    const Bot::NavGraph& map = view.Map();
    const Cell here = view.CellOf(Who::Abe());
    const Cell ridden = mHoney.mCell < 0 ? -1 : map.Nodes()[static_cast<std::size_t>(mHoney.mCell)].mTwin;
    std::vector<s32> way = here < 0 || ridden < 0 ? std::vector<s32>() : view.WayEdges(here, ridden, true);
    const auto comes = std::find_if(way.begin(), way.end(), [&](s32 at) { return view.ScreenOfCell(map.Edges()[static_cast<std::size_t>(at)].mTo) == view.ScreenOfCell(mHoney.mCell); });
    if (comes == way.end())
    {
        return {}; // (no way, or it is on that screen: nothing is to be done but to wait)
    }
    const s32 last = *comes;
    const bool lift = map.Edges()[static_cast<std::size_t>(last)].mKind == Bot::EdgeKind::eLift;
    way.erase(lift ? comes : comes + 1, way.end());
    Line line = WayLine(map, way, Bot::Gait::eRun);
    lift ? line.push_back(Step::Edge(last, true)) : void();
    line.push_back(Step::Until(BeastEats()));
    return {line};
}

void Sting::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Beast::Honey>& honeys = view.TheBeast().mHoneys;
    bool bees = std::any_of(view.Targets().begin(), view.Targets().end(), [](const Target& target) { return target.mFalls; });
    for (const Lever& lever : view.Levers())
    {
        if (lever.mBees && !honeys.empty())
        {
            offers.Add<Sting>(lever, honeys);
            bees = true;
        }
    }
    bees && !honeys.empty() && !view.IsTrue(BeastEats()) ? offers.Add<Bait>(honeys.front()) : void();
}

} // namespace BotCore
