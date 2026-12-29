#include "AllOn.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>

namespace BotCore {

Facts AllOn::Preconditions() const
{
    Facts needs;
    for (const s32 input : mWorks.mInputs)
    {
        needs.push_back(SwitchIs(input, 1));
    }
    needs.insert(needs.end(), mExit >= 0 ? 1 : 0, In(Who::Abe(), {PlaceKind::eExit, static_cast<u32>(mExit)}));
    return needs;
}

Facts AllOn::ExpectedResult() const
{
    Facts changes = {SwitchIs(mWorks.mSwitch, 1)};
    for (const u32 thing : mWorks.mHangs)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

static const std::size_t kFloorsTried = 3; // search: the nearest floors to wait on

// Other floors than that of a hunter that is awake on his screen (none: in front of a way out, or with nobody about)
std::vector<Cell> AllOn::WaitsAt(const WorldView& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    const auto by = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return here >= 0 && hunter.mCell >= 0 && !hunter.mAsleep && view.ScreenOfCell(hunter.mCell) == view.ScreenOfCell(here); });
    return mExit >= 0 || by == view.Hunters().end() ? std::vector<Cell>() : view.Rests(by->mCell, here, false, kFloorsTried);
}

Lines AllOn::InputToPerform(const WorldView& view) const
{
    const Step wait = Step::Until(SwitchIs(mWorks.mSwitch, 1));
    Lines lines = {{wait}};
    for (const Cell cell : WaitsAt(view))
    {
        lines.push_back(WayLine(view.Map(), view.WayEdges(view.CellOf(Who::Abe()), cell, true), Bot::Gait::eRun));
        lines.back().push_back(wait);
    }
    return lines;
}

Cell AllOn::EndCell(const WorldView& view, std::size_t variant) const
{
    const std::vector<Cell> cells = WaitsAt(view);
    return variant == 0 || variant > cells.size() ? view.CellOf(Who::Abe()) : cells[variant - 1];
}

void AllOn::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Works& works : view.AllWorks())
    {
        if (!works.mAtOnce && !view.IsTrue(SwitchIs(works.mSwitch, 1)))
        {
            const Bot::NavGraph& map = view.Map();
            const auto exit = std::find_if(map.Exits().begin(), map.Exits().end(), [&](const Bot::NavExit& e) { return map.Input().mFeatures[static_cast<std::size_t>(e.mFeature)].mSwitch == works.mSwitch; });
            offers.Add<AllOn>(works, exit == map.Exits().end() ? -1 : static_cast<s32>(exit - map.Exits().begin()));
        }
    }
}

} // namespace BotCore
