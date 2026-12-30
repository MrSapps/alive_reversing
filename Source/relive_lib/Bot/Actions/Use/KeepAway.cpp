#include "KeepAway.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <iterator>
#include <map>

namespace BotCore {

static const std::size_t kFloors = 3; // search: the nearest floors of his screen, his own first
static const s32 kTimesAtMost = 6;    // search: floors he goes to before the door
static const std::size_t kWithRests = 4; // search: up to so many floors he may rest on each before he goes on
static const s32 kRest = 18;          // search: turns: one that jumps at him has gone past him or not
static const s32 kTimesAWalk = 3;     // search: dearer than to wait before the door, where he can

Facts KeepAway::Preconditions() const
{
    Facts needs;
    std::transform(mWorks.mInputs.begin(), mWorks.mInputs.end(), std::back_inserter(needs), [](s32 input) { return SwitchIs(input, 1); });
    return needs;
}

Facts KeepAway::ExpectedResult() const
{
    Facts changes = {SwitchIs(mWorks.mSwitch, 1), In(Who::Abe(), {PlaceKind::eExit, mExit})};
    std::transform(mWorks.mHangs.begin(), mWorks.mHangs.end(), std::back_inserter(changes), [](u32 thing) { return Changed(thing); });
    return changes;
}

bool KeepAway::Destination(Place& place) const
{
    place = {PlaceKind::eExit, mExit};
    return true;
}

Cell KeepAway::EndCell(const WorldView& view, std::size_t) const
{
    const std::vector<Cell> cells = view.CellsOf({PlaceKind::eExit, mExit});
    return cells.empty() ? -1 : cells.front();
}

s32 KeepAway::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost;
}

std::vector<Cell> KeepAway::Floors(const WorldView& view)
{
    const Cell here = view.CellOf(Who::Abe());
    const auto hunts = [&](const Hunter& hunter) { return hunter.mCell >= 0 && !hunter.mAsleep && view.ScreenOfCell(hunter.mCell) == view.ScreenOfCell(here); };
    std::map<s32, std::pair<s32, Cell>> nearest; // the floor -> the frames there, the cell
    for (std::size_t i = 0; here >= 0 && std::any_of(view.Hunters().begin(), view.Hunters().end(), hunts) && i < view.Map().Nodes().size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        const bool there = !view.Map().Nodes()[i].mRide && view.ScreenOfCell(cell) == view.ScreenOfCell(here);
        const s32 frames = there ? view.WalkFrames(here, cell) : -1;
        const auto known = nearest.find(view.FloorOf(cell));
        if (frames >= 0 && !WorldView::GoesThroughAThing(frames) && (known == nearest.end() || frames < known->second.first))
        {
            nearest[view.FloorOf(cell)] = {frames, cell};
        }
    }
    std::vector<std::pair<s32, Cell>> found;
    std::transform(nearest.begin(), nearest.end(), std::back_inserter(found), [](const auto& at) { return at.second; });
    std::sort(found.begin(), found.end());
    found.resize(std::min(found.size(), kFloors));
    std::vector<Cell> cells;
    std::transform(found.begin(), found.end(), std::back_inserter(cells), [](const auto& at) { return at.second; });
    return cells;
}

// From floor to floor, and to the door (none: the map has no way of one of these)
Line KeepAway::Round(const WorldView& view, std::vector<Stop> stops) const
{
    stops.push_back({EndCell(view, 0), false});
    Line line;
    Cell from = view.CellOf(Who::Abe());
    for (const auto& [to, rests] : stops)
    {
        const Line leg = WayLine(view.Map(), view.WayEdges(from, to, true), Bot::Gait::eRun);
        if (leg.empty() && to != from)
        {
            return {};
        }
        line.insert(line.end(), leg.begin(), leg.end());
        line.insert(line.end(), rests ? 1 : 0, Step::Hold(0, kRest));
        from = to;
    }
    line.push_back(Step::Until(SwitchIs(mWorks.mSwitch, 1)));
    return line;
}

// Every round of the floors, the shortest first: which of them is free next, and when, is a matter of who is after him
Lines KeepAway::InputToPerform(const WorldView& view) const
{
    const std::vector<Cell> floors = EndCell(view, 0) < 0 ? std::vector<Cell>() : Floors(view);
    std::vector<std::vector<Stop>> rounds = {{}};
    Lines lines;
    for (s32 times = 1; times <= kTimesAtMost; times++)
    {
        std::vector<std::vector<Stop>> longer;
        for (const std::vector<Stop>& round : rounds)
        {
            for (std::size_t i = 0; i < 2 * floors.size(); i++)
            {
                const Stop next = {floors[i / 2], i % 2 != 0};
                std::vector<Stop> stops = round;
                stops.push_back(next);
                const bool there = next.first == (round.empty() ? view.CellOf(Who::Abe()) : round.back().first);
                const bool restsLate = stops.size() > kWithRests && std::any_of(stops.begin(), stops.end(), [](const Stop& stop) { return stop.second; });
                const Line line = there || restsLate ? Line() : Round(view, stops);
                if (!line.empty())
                {
                    lines.push_back(line);
                    longer.push_back(stops);
                }
            }
        }
        rounds = std::move(longer);
    }
    return lines;
}

void KeepAway::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Bot::NavExit>& exits = view.Map().Exits();
    for (const Works& works : Floors(view).size() < 2 ? std::vector<Works>() : view.AllWorks())
    {
        for (std::size_t i = 0; !works.mAtOnce && !view.IsTrue(SwitchIs(works.mSwitch, 1)) && i < exits.size(); i++)
        {
            if (view.Map().Input().mFeatures[static_cast<std::size_t>(exits[i].mFeature)].mSwitch == works.mSwitch)
            {
                offers.Add<KeepAway>(works, static_cast<u32>(i));
            }
        }
    }
}

} // namespace BotCore
