#include "StepOn.hpp"
#include "../Mudokons/Lead.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

static const Bot::Gait kGaits[] = {Bot::Gait::eRun, Bot::Gait::eWalk, Bot::Gait::eSneak};
static const std::size_t kCellsTried = 2; // search: the nearest cells of a zone, a plate has one

Facts StepOn::ChangesOf(const Lever& step)
{
    Facts changes = {SwitchIs(step.mSwitch, step.mValueAfterPull)};
    changes.insert(changes.end(), step.mFollow.begin(), step.mFollow.end());
    for (const u32 thing : step.mHangs)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

Facts StepOn::ExpectedResult() const
{
    Facts changes = ChangesOf(mStep);
    changes.push_back(In(Who::Abe(), {PlaceKind::eLeverStand, mStep.mId}));
    return changes;
}

Facts StepOn::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom({PlaceKind::eLeverStand, mStep.mId}))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

bool StepOn::Destination(Place& place) const
{
    place = {PlaceKind::eLeverStand, mStep.mId};
    return true;
}

std::size_t StepOn::GaitsPerWay() const
{
    return std::size(kGaits);
}

// (the timers it starts turn theirs by themselves)
Facts StepOn::ComesLater() const
{
    return mStep.mFollow;
}

std::vector<Cell> StepOn::Cells(const WorldView& view) const
{
    std::vector<Cell> cells = Lead::CellsByWay(view, {PlaceKind::eLeverStand, mStep.mId});
    cells.resize(std::min(cells.size(), kCellsTried));
    return cells;
}

// The cell a step from it that is not on the plate (-1: there is none)
Cell StepOn::BesideIt(const WorldView& view, const Lever& step, Cell on)
{
    const std::vector<Bot::NavEdge>& edges = view.Map().Edges();
    const auto off = std::find_if(edges.begin(), edges.end(), [&](const Bot::NavEdge& edge) {
        const bool stillOn = std::any_of(step.mStands.begin(), step.mStands.end(), [&edge](const Lever::Stand& stand) { return stand.mCell == edge.mTo; });
        return edge.mFrom == on && edge.mKind == Bot::EdgeKind::eWalk && !stillOn;
    });
    return off == edges.end() ? -1 : off->mTo;
}

// By the map's way, or a cell off and back where he stands on it already, and until the switch is turned
Line StepOn::To(const WorldView& view, Cell cell, Bot::Gait gait) const
{
    const Cell here = view.CellOf(Who::Abe());
    Line line;
    if (cell == here)
    {
        const Cell beside = BesideIt(view, mStep, here);
        line = beside < 0 ? Line() : Line{Step::MoveTo(beside, gait), Step::MoveTo(cell, gait)};
    }
    else
    {
        line = WayLine(view.Map(), view.WayEdges(here, cell, gait == Bot::Gait::eRun), gait);
    }
    if (!line.empty())
    {
        line.push_back(Step::Until(SwitchIs(mStep.mSwitch, mStep.mValueAfterPull)));
        std::transform(mStep.mFollow.begin(), mStep.mFollow.end(), std::back_inserter(line), [](const Fact& other) { return Step::Until(other); });
    }
    return line;
}

// Each cell by each gait. With one that hunts on his floor each once more at a run that begins as he lands or turns: the stand and the walk before a run are the end of him then
Lines StepOn::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const std::vector<Cell> cells = Cells(view);
    for (const Cell cell : cells)
    {
        std::transform(std::begin(kGaits), std::end(kGaits), std::back_inserter(lines), [&](Bot::Gait gait) { return To(view, cell, gait); });
    }
    for (const Cell cell : view.HunterIsOnHisFloor() ? cells : std::vector<Cell>())
    {
        Line line = To(view, cell, Bot::Gait::eRun);
        const bool runs = !line.empty() && line[0].mKind == Step::Kind::eMoveTo;
        if (runs)
        {
            line[0].mKeen = true;
            lines.push_back(line);
        }
    }
    return lines;
}

Cell StepOn::EndCell(const WorldView& view, std::size_t variant) const
{
    const std::vector<Cell> cells = Cells(view);
    const std::size_t byGaits = cells.size() * GaitsPerWay();
    const std::size_t way = variant < byGaits ? variant / GaitsPerWay() : variant - byGaits;
    return way < cells.size() ? cells[way] : -1;
}

void StepOn::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Lever& step : view.Steps())
    {
        if (!view.IsTrue(SwitchIs(step.mSwitch, step.mValueAfterPull)))
        {
            offers.Add<StepOn>(step);
        }
    }
}

} // namespace BotCore
