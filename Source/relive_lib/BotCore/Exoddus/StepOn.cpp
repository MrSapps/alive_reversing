#include "StepOn.hpp"
#include "../Actions/Lead.hpp"
#include "../Line.hpp"
#include <algorithm>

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

Facts StepOn::Changes() const
{
    Facts changes = ChangesOf(mStep);
    changes.push_back(In(Who::Abe(), {PlaceKind::eLeverStand, mStep.mId}));
    return changes;
}

Facts StepOn::Leaves(const View& view) const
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

std::vector<Cell> StepOn::Cells(const View& view) const
{
    std::vector<Cell> cells = Lead::CellsByWay(view, {PlaceKind::eLeverStand, mStep.mId});
    cells.resize(std::min(cells.size(), kCellsTried));
    return cells;
}

// The cell a step from it that is not on the plate (-1: there is none)
static Cell BesideIt(const View& view, const Lever& step, Cell on)
{
    const std::vector<Bot::NavEdge>& edges = view.Map().Edges();
    const auto off = std::find_if(edges.begin(), edges.end(), [&](const Bot::NavEdge& edge) {
        const bool stillOn = std::any_of(step.mStands.begin(), step.mStands.end(), [&edge](const Lever::Stand& stand) { return stand.mCell == edge.mTo; });
        return edge.mFrom == on && edge.mKind == Bot::EdgeKind::eWalk && !stillOn;
    });
    return off == edges.end() ? -1 : off->mTo;
}

Lines StepOn::Do(const View& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    for (const Cell cell : Cells(view))
    {
        for (const Bot::Gait gait : kGaits)
        {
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
            const std::size_t way = line.size();
            line.push_back(Step::Until(SwitchIs(mStep.mSwitch, mStep.mValueAfterPull)));
            for (const Fact& other : mStep.mFollow)
            {
                line.push_back(Step::Until(other));
            }
            lines.push_back(way == 0 ? Line() : line);
        }
    }
    return lines;
}

Cell StepOn::EndCell(const View& view, std::size_t variant) const
{
    const std::vector<Cell> cells = Cells(view);
    const std::size_t way = variant / GaitsPerWay();
    return way < cells.size() ? cells[way] : -1;
}

void StepOn::Find(const View& view, Offers& offers)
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
