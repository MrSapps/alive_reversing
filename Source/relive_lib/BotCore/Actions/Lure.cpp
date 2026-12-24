#include "Lure.hpp"
#include "../Line.hpp"
#include <algorithm>
#include <map>

namespace BotCore {

static const s32 kTimesAWalk = 4;       // search: dearer than any way round it
static const std::size_t kRestsTried = 4; // search: the nearest floors to run back to

static s32 ScreenOf(const View& view, Cell cell)
{
    const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(cell)];
    return view.Map().CameraOf(node.mX, node.mY);
}

// The cells of his way to it, as far as the first on its screen (none: he has no way there)
std::vector<Cell> Lure::WayIn(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || mHunter.mCell < 0)
    {
        return {};
    }
    std::vector<Cell> way = {here};
    if (ScreenOf(view, here) == ScreenOf(view, mHunter.mCell))
    {
        return way;
    }
    for (const s32 edge : view.WayEdges(here, mHunter.mCell))
    {
        way.push_back(view.Map().Edges()[static_cast<std::size_t>(edge)].mTo);
        if (ScreenOf(view, way.back()) == ScreenOf(view, mHunter.mCell))
        {
            return way;
        }
    }
    return {};
}

// The nearest cell of each other floor than its own, the nearest floor first
std::vector<Cell> Lure::Rests(const View& view, Cell in) const
{
    std::map<s32, std::pair<s32, Cell>> nearest; // the stretch of floor -> the frames there, the cell
    for (std::size_t i = 0; in >= 0 && i < view.Map().Nodes().size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        const s32 stretch = view.StretchOf(cell);
        const s32 frames = stretch == view.StretchOf(mHunter.mCell) || view.Map().Nodes()[i].mRide ? -1 : view.WalkFrames(in, cell);
        if (frames >= 0 && (nearest.count(stretch) == 0 || frames < nearest[stretch].first))
        {
            nearest[stretch] = {frames, cell};
        }
    }
    std::vector<std::pair<s32, Cell>> found;
    std::transform(nearest.begin(), nearest.end(), std::back_inserter(found), [](const auto& at) { return at.second; });
    std::sort(found.begin(), found.end());
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < std::min(found.size(), kRestsTried); i++)
    {
        cells.push_back(found[i].second);
    }
    return cells;
}

// As far as the last cell before its screen, then on by the key until it is after him: how far that is it decides
Line Lure::GoIn(const View& view, const std::vector<Cell>& way, Bot::Gait gait) const
{
    if (way.size() < 2)
    {
        return {Step::Until(Hunts(mHunter.mId))};
    }
    const Cell last = way[way.size() - 2];
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const bool left = nodes[static_cast<std::size_t>(way.back())].mX < nodes[static_cast<std::size_t>(last)].mX;
    Line line = WayLine(view.Map(), view.WayEdges(way[0], last, gait == Bot::Gait::eRun), gait);
    line.push_back(Step::HoldUntil((gait == Bot::Gait::eRun ? Bot::Btn::eRun : 0) | (left ? Bot::Btn::eLeft : Bot::Btn::eRight), Hunts(mHunter.mId)));
    return line;
}

Lines Lure::Do(const View& view) const
{
    const std::vector<Cell> way = WayIn(view);
    Lines lines;
    for (const Cell rest : way.empty() ? std::vector<Cell>() : Rests(view, way.back()))
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk}) // (from a walk he turns at once, a run slides on)
        {
            Line line = GoIn(view, way, gait);
            const Line back = WayLine(view.Map(), view.WayEdges(way.back(), rest, true), Bot::Gait::eRun);
            line.insert(line.end(), back.begin(), back.end());
            line.push_back(Step::Until(Hunts(mHunter.mId, false)));
            lines.push_back(line);
        }
    }
    return lines;
}

Cell Lure::EndCell(const View& view, std::size_t variant) const
{
    const std::vector<Cell> way = WayIn(view);
    const std::vector<Cell> rests = way.empty() ? std::vector<Cell>() : Rests(view, way.back());
    return variant / GaitsPerWay() < rests.size() ? rests[variant / GaitsPerWay()] : -1;
}

s32 Lure::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost;
}

void Lure::Find(const View& view, Offers& offers)
{
    for (const Hunter& hunter : view.Hunters())
    {
        offers.Add<Lure>(hunter);
    }
}

} // namespace BotCore
