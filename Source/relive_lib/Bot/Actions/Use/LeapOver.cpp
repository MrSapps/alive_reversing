#include "LeapOver.hpp"
#include "../Mudokons/Lead.hpp"

namespace BotCore {

static const s32 kTimesALeap = 36;            // search: dearer than what keeps who hunts there away, but for walking it off
static const std::size_t kLongEnough = 5;     // search: a floor shorter than this has no room to come down on
static const std::size_t kFloorsTried = 2;    // search: the first floors of the way that somebody is on
static const s32 kFarthest = 10;              // search: cells it is away as he sets out, the most and the fewest
static const s32 kNearest = 4;                // search: the fewest of them
static const s32 kRunUps = 3;                 // search: cells he runs before he jumps, at the most (0: he jumps from a stand)
static const s32 kWaitsForIt = 240;           // search: turns it is waited for on that floor

Facts LeapOver::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

// Somebody is on the floor of that cell, or is let out on to it
static bool SomebodyIsOn(const WorldView& view, Cell cell)
{
    const auto there = [&](const auto& who) { return who.mCell >= 0 && view.FloorOf(who.mCell) == view.FloorOf(cell); };
    return std::any_of(view.Hunters().begin(), view.Hunters().end(), there) || std::any_of(view.Kennels().begin(), view.Kennels().end(), there);
}

// From where he stands on that floor over who comes there: run up so many cells
static Line Over(const Bot::NavGraph& map, const std::vector<s32>& way, std::size_t at, s32 runUp)
{
    const Bot::NavEdge& first = map.Edges()[static_cast<std::size_t>(way[at])];
    if (runUp == 0)
    {
        return {Step::Face(first.mLeft), Step::Press(Bot::Btn::eHop)};
    }
    Step jump = Step::RunJump(map.Edges()[static_cast<std::size_t>(way[at + static_cast<std::size_t>(runUp) - 1])].mTo, first.mLeft);
    jump.mRunsOn = true;
    return {jump};
}

Lines LeapOver::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Bot::NavGraph& map = view.Map();
    const std::vector<Cell> cells = Lead::CellsByWay(view, mPlace);
    const std::vector<s32> way = cells.empty() ? std::vector<s32>() : view.WayEdges(view.CellOf(Who::Abe()), cells[0], true);
    const auto edge = [&](std::size_t i) -> const Bot::NavEdge& { return map.Edges()[static_cast<std::size_t>(way[i])]; };
    std::size_t floors = 0;
    for (std::size_t at = 0, end = 0; at < way.size() && floors < kFloorsTried; at = std::max(end, at + 1))
    {
        for (end = at; end < way.size() && edge(end).mKind == Bot::EdgeKind::eWalk && edge(end).mLeft == edge(at).mLeft; end++)
        {
        }
        if (end - at < kLongEnough || !SomebodyIsOn(view, edge(at).mFrom))
        {
            continue;
        }
        floors++;
        const auto turn = way.begin() + static_cast<std::ptrdiff_t>(at);
        const Line on = WayLine(map, {turn, way.end()}, Bot::Gait::eRun);
        for (s32 away = kFarthest; away >= kNearest; away--)
        {
            for (s32 runUp = 0; runUp <= kRunUps; runUp++)
            {
                Line line = WayLine(map, {way.begin(), turn}, Bot::Gait::eRun);
                line.push_back(Step::Until(RunsAtHim(edge(at).mLeft, away), kWaitsForIt));
                const Line over = Over(map, way, at, runUp);
                line.insert(line.end(), over.begin(), over.end());
                line.insert(line.end(), on.begin(), on.end());
                line[line.size() - on.size()].mKeen = on.front().mKind == Step::Kind::eMoveTo;
                lines.push_back(line);
            }
        }
    }
    return lines;
}

Cell LeapOver::EndCell(const WorldView& view, std::size_t) const
{
    const std::vector<Cell> cells = Lead::CellsByWay(view, mPlace);
    return cells.empty() ? -1 : cells[0];
}

s32 LeapOver::Cost(const Bot::NavGraph&) const
{
    return kTimesALeap * kRoughCost;
}

bool LeapOver::IsWanted(const WorldView& view, const Place& place)
{
    const auto lever = std::find_if(view.Levers().begin(), view.Levers().end(), [&place](const Lever& l) { return l.mId == place.mId; });
    const bool open = place.mKind == PlaceKind::eLeverStand && lever != view.Levers().end() && !(lever->mSwitch > 1 && view.IsTrue(SwitchIs(lever->mSwitch, lever->mValueAfterPull)));
    return (open || place.mKind == PlaceKind::eExit) && !view.IsTrue(In(Who::Abe(), place));
}

void LeapOver::Find(const WorldView& view, PossibleActions& offers)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || (view.Hunters().empty() && view.Kennels().empty()))
    {
        return;
    }
    for (const Place& place : view.Places())
    {
        if (IsWanted(view, place) && !LeapOver(place).InputToPerform(view).empty())
        {
            offers.Add<LeapOver>(place);
        }
    }
}

} // namespace BotCore
