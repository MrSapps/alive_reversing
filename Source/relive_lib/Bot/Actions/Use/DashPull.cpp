#include "DashPull.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kTimesAPull = 12; // search: dearer than to do something about who has him there

// (at a run only: he goes there because he can not wait.) After the lines that end at the lever come the same with the run back to where he set out from: what
// falls on who stands at the lever (a crate, time after time) lets him in, pull and out between two of them
Lines DashPull::InputToPerform(const WorldView& view) const
{
    Lines lines;
    Lines back;
    const Lines ways = mGo.InputToPerform(view);
    for (std::size_t i = 0; i < ways.size(); i += mGo.GaitsPerWay())
    {
        WorldView there = view;
        const Cell at = mGo.EndCell(view, i);
        there.PretendAt(Who::Abe(), at);
        const Lines pulls = mPull.InputToPerform(there);
        lines.push_back(pulls.empty() ? Line() : ways[i]);
        if (!pulls.empty() && !ways[i].empty())
        {
            lines.back().insert(lines.back().end(), pulls[0].begin(), pulls[0].end());
        }
        const Line out = lines.back().empty() ? Line() : WayLine(view.Map(), view.WayEdges(at, view.CellOf(Who::Abe()), true), Bot::Gait::eRun);
        back.push_back(out.empty() ? Line() : lines.back());
        back.back().insert(back.back().end(), out.begin(), out.end());
    }
    lines.insert(lines.end(), back.begin(), back.end());
    return lines;
}

Cell DashPull::EndCell(const WorldView& view, std::size_t variant) const
{
    const std::size_t ways = mGo.InputToPerform(view).size() / std::max<std::size_t>(mGo.GaitsPerWay(), 1);
    return variant >= ways ? view.CellOf(Who::Abe()) : mGo.EndCell(view, variant * mGo.GaitsPerWay());
}

s32 DashPull::Cost(const Bot::NavGraph&) const
{
    return kTimesAPull * kRoughCost;
}

void DashPull::Find(const WorldView& view, PossibleActions& offers)
{
    const Cell here = view.CellOf(Who::Abe());
    for (const Lever& lever : here >= 0 && view.IsTrue(HoldsNobody()) ? view.Levers() : std::vector<Lever>())
    {
        const bool isSet = lever.mSwitch > 1 && view.IsTrue(SwitchIs(lever.mSwitch, lever.mValueAfterPull));
        const bool near = std::any_of(lever.mStands.begin(), lever.mStands.end(), [&](const Lever::Stand& stand) { return stand.mCell != here && view.ScreenOfCell(stand.mCell) == view.ScreenOfCell(here); });
        const bool there = std::any_of(lever.mStands.begin(), lever.mStands.end(), [here](const Lever::Stand& stand) { return stand.mCell == here; });
        if (lever.mKind == Lever::Kind::eLever && !isSet && near && !there)
        {
            offers.Add<DashPull>(lever);
        }
    }
}

} // namespace BotCore
