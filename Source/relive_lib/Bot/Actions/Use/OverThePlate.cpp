#include "OverThePlate.hpp"
#include "StepOn.hpp"
#include "../Mudokons/Lead.hpp"
#include "LeapOver.hpp"

namespace BotCore {

static const s32 kTimesOver = 12; // search: dearer than to do something about who has him there

Facts OverThePlate::ExpectedResult() const
{
    Facts changes = StepOn::ChangesOf(mStep);
    changes.push_back(In(Who::Abe(), mPlace));
    return changes;
}

Facts OverThePlate::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

// The nearest cell of the plate (-1: he has no way to it)
static Cell On(const WorldView& view, const Lever& step)
{
    const std::vector<Cell> cells = Lead::CellsByWay(view, {PlaceKind::eLeverStand, step.mId});
    return cells.empty() ? -1 : cells[0];
}

// The world as it is once he has stepped on it: he is there and the switch is turned
static WorldView After(const WorldView& view, const Lever& step, Cell on)
{
    WorldView after = view;
    after.PretendAt(Who::Abe(), on);
    after.SetTrue(SwitchIs(step.mSwitch, step.mValueAfterPull));
    std::for_each(step.mFollow.begin(), step.mFollow.end(), [&after](const Fact& other) { after.SetTrue(other); });
    return after;
}

// Where he steps off to when he stands on it: the side he comes back from in the very run he goes on by, else the other
static Cell Off(const WorldView& view, const Lever& step, Cell on, bool goesLeft)
{
    const Bot::NavNode& at = view.Map().Nodes()[static_cast<std::size_t>(on)];
    const Cell off = view.Map().NodeAt(at.mX + (goesLeft ? 1 : -1) * Bot::NavGraph::GridStep(at.mHalf), at.mY, at.mHalf);
    return off >= 0 && off != on && !view.WayEdges(off, on, true).empty() ? off : StepOn::BesideIt(view, step, on);
}

Lines OverThePlate::InputToPerform(const WorldView& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    const Cell on = On(view, mStep);
    const Cell to = EndCell(view, 0);
    const std::vector<s32> beyond = to < 0 ? std::vector<s32>() : After(view, mStep, on).WayEdges(on, to, true);
    const Cell from = on != here ? here : beyond.empty() ? -1 : Off(view, mStep, on, view.Map().Edges()[static_cast<std::size_t>(beyond[0])].mLeft);
    std::vector<s32> way = from < 0 || to < 0 ? std::vector<s32>() : view.WayEdges(from, on, true);
    if (way.empty() || beyond.empty())
    {
        return {};
    }
    way.insert(way.end(), beyond.begin(), beyond.end());
    Line line = from == here ? Line() : Line{Step::MoveTo(from, Bot::Gait::eRun)};
    const Line run = WayLine(view.Map(), way, Bot::Gait::eRun);
    line.insert(line.end(), run.begin(), run.end());
    Lines lines = {line};
    if (line[0].mKind == Step::Kind::eMoveTo) // (once more with the run begun as he lands or turns)
    {
        line[0].mKeen = true;
        lines.push_back(line);
    }
    return lines;
}

Cell OverThePlate::EndCell(const WorldView& view, std::size_t) const
{
    const Cell on = On(view, mStep);
    const std::vector<Cell> cells = on < 0 ? std::vector<Cell>() : Lead::CellsByWay(After(view, mStep, on), mPlace);
    return cells.empty() ? -1 : cells[0];
}

s32 OverThePlate::Cost(const Bot::NavGraph&) const
{
    return kTimesOver * kRoughCost;
}

void OverThePlate::Find(const WorldView& view, PossibleActions& offers)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || view.Hunters().empty() || view.Steps().empty())
    {
        return;
    }
    const std::vector<s32> now = view.FramesFrom(here);
    for (const Lever& step : view.Steps())
    {
        const Cell on = On(view, step);
        if (on < 0 || view.ScreenOfCell(on) != view.ScreenOfCell(here) || view.IsTrue(SwitchIs(step.mSwitch, step.mValueAfterPull)))
        {
            continue;
        }
        const WorldView after = After(view, step, on);
        const std::vector<s32> then = after.FramesFrom(on);
        const auto free = [](const std::vector<s32>& frames, const std::vector<Cell>& cells) {
            return std::any_of(cells.begin(), cells.end(), [&frames](Cell cell) { return frames[static_cast<std::size_t>(cell)] >= 0 && !WorldView::GoesThroughAThing(frames[static_cast<std::size_t>(cell)]); });
        };
        for (const Place& place : view.Places())
        {
            const std::vector<Cell> cells = LeapOver::IsWanted(view, place) ? view.CellsOf(place) : std::vector<Cell>();
            if (!cells.empty() && !now.empty() && !then.empty() && !free(now, cells) && free(then, cells))
            {
                offers.Add<OverThePlate>(step, place);
            }
        }
    }
}

} // namespace BotCore
