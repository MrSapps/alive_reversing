#include "DashPull.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kTimesAPull = 12; // search: dearer than to do something about who has him there

// (at a run only: he goes there because he can not wait)
Lines DashPull::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Lines ways = mGo.InputToPerform(view);
    for (std::size_t i = 0; i < ways.size(); i += mGo.GaitsPerWay())
    {
        WorldView there = view;
        there.PretendAt(Who::Abe(), mGo.EndCell(view, i));
        const Lines pulls = mPull.InputToPerform(there);
        lines.push_back(pulls.empty() ? Line() : ways[i]);
        if (!pulls.empty() && !ways[i].empty())
        {
            lines.back().insert(lines.back().end(), pulls[0].begin(), pulls[0].end());
        }
    }
    return lines;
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
