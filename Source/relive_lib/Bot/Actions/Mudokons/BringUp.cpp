#include "BringUp.hpp"
#include "Call.hpp"
#include "Work.hpp"
#include <set>

namespace BotCore {

// Where he is no more: every place with no cell on that screen
Facts BringUp::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.Places())
    {
        const std::vector<Cell> cells = view.CellsOf(place);
        std::none_of(cells.begin(), cells.end(), [&](Cell cell) { return view.ScreenOfCell(cell) == mScreen; }) ? left.push_back(In(Who::Abe(), place)) : void();
    }
    return left;
}

// As far as the first cell of the screen, or all the way to the wheels
Lines BringUp::InputToPerform(const WorldView& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    Lines lines;
    for (const bool allTheWay : {false, true})
    {
        for (const Bot::Gait gait : {Bot::Gait::eWalk, Bot::Gait::eRun})
        {
            std::vector<s32> edges = view.WayEdges(here, mTo, gait == Bot::Gait::eRun);
            const auto on = std::find_if(edges.begin(), edges.end(), [&](s32 edge) { return view.ScreenOfCell(view.Map().Edges()[static_cast<std::size_t>(edge)].mTo) == mScreen; });
            edges.erase(allTheWay || on == edges.end() ? edges.end() : on + 1, edges.end());
            Line line = edges.empty() ? Line() : Work::WayWithACrew(view, edges, gait, {mMud});
            line.push_back(Step::Until(BidesOn(mMud, mScreen)));
            lines.push_back(line);
        }
    }
    return lines;
}

void BringUp::Find(const WorldView& view, PossibleActions& offers)
{
    std::set<u32> done;
    for (const Works& works : view.AllWorks())
    {
        s32 screen = -1;
        for (const std::vector<u32>& crew : works.WantsACrew() && !view.IsTrue(SwitchIs(works.mSwitch, 1)) ? view.CrewsFor(works, screen) : std::vector<std::vector<u32>>())
        {
            const auto wheel = std::find_if(view.Levers().begin(), view.Levers().end(), [&works](const Lever& lever) { return lever.mId == works.mWheels.front(); });
            for (const u32 mud : crew)
            {
                if (!view.IsTrue(BidesOn(mud, screen)) && done.insert(mud).second)
                {
                    offers.Add<Call>(mud);
                    offers.Add<BringUp>(mud, wheel->mStands[0].mCell, screen);
                }
            }
        }
    }
}

} // namespace BotCore
