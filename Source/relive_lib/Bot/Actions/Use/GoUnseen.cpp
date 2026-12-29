#include "GoUnseen.hpp"
#include "Vanish.hpp"
#include "../Mudokons/Lead.hpp"

namespace BotCore {

static const std::size_t kTurnsTried = 8; // search: the turns of the way at which he chants, the last ones first

Facts GoUnseen::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

// A turn of the way: what comes after it is taken another way than what was before (a floor walked along, a jump, a well)
Lines GoUnseen::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Bot::NavGraph& map = view.Map();
    const std::vector<Cell> cells = Lead::CellsByWay(view, mPlace);
    const std::vector<s32> way = cells.empty() ? std::vector<s32>() : view.WayEdges(view.CellOf(Who::Abe()), cells[0], true);
    const auto kind = [&](std::size_t i) { return map.Edges()[static_cast<std::size_t>(way[i])].mKind; };
    for (std::size_t at = way.size(); at-- > 1 && lines.size() < 2 * kTurnsTried;)
    {
        const bool low = map.Nodes()[static_cast<std::size_t>(map.Edges()[static_cast<std::size_t>(way[at])].mFrom)].mLow;
        if (kind(at) == kind(at - 1) || low)
        {
            continue;
        }
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            Line line = WayLine(map, {way.begin(), way.begin() + static_cast<std::ptrdiff_t>(at)}, gait);
            line.push_back(Step::HoldUntil(Bot::Btn::eChant, Unseen()));
            line.push_back(Step::Until(ChantOver()));
            const Line on = WayLine(map, {way.begin() + static_cast<std::ptrdiff_t>(at), way.end()}, gait);
            line.insert(line.end(), on.begin(), on.end());
            lines.push_back(line);
        }
    }
    return lines;
}

void GoUnseen::Find(const WorldView& view, PossibleActions& offers)
{
    // (the lock that gives the power is a step of the same plan: a plan that knew of the chant on the spot only would use the power up before he is there)
    if (!Vanish::CanHaveThePower(view))
    {
        return;
    }
    const Cell here = view.CellOf(Who::Abe());
    // (by the map alone: what had him on that way before is a creature as often as not, and it will not see him now)
    const std::vector<s32> dear = view.DearEdges();
    view.SetDearEdges({});
    const std::vector<s32> frames = view.FramesFrom(here);
    view.SetDearEdges(dear);
    for (const Place& place : view.Places())
    {
        const std::vector<Cell> cells = place.mKind == PlaceKind::eLeverStand || place.mKind == PlaceKind::eExit ? view.CellsOf(place) : std::vector<Cell>();
        const bool reaches = !frames.empty() && std::any_of(cells.begin(), cells.end(), [&](Cell cell) { return frames[static_cast<std::size_t>(cell)] > 0 && !WorldView::GoesThroughAThing(frames[static_cast<std::size_t>(cell)]); }); // (what shuts the way is changed first)
        if (reaches && !view.IsTrue(In(Who::Abe(), place)))
        {
            offers.Add<GoUnseen>(place);
        }
    }
}

} // namespace BotCore
