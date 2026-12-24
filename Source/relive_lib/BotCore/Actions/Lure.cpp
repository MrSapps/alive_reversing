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

// The first cell of its screen on his way to it (-1: he has no way there)
Cell Lure::In(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || mHunter.mCell < 0 || ScreenOf(view, here) == ScreenOf(view, mHunter.mCell))
    {
        return mHunter.mCell < 0 ? -1 : here;
    }
    for (const s32 edge : view.WayEdges(here, mHunter.mCell))
    {
        const Cell to = view.Map().Edges()[static_cast<std::size_t>(edge)].mTo;
        if (ScreenOf(view, to) == ScreenOf(view, mHunter.mCell))
        {
            return to;
        }
    }
    return -1;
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

Lines Lure::Do(const View& view) const
{
    const Cell in = In(view);
    Lines lines;
    for (const Cell rest : Rests(view, in))
    {
        Line line = WayLine(view.Map(), view.WayEdges(view.CellOf(Who::Abe()), in), Bot::Gait::eRun);
        line.push_back(Step::Until(Hunts(mHunter.mId)));
        const Line back = WayLine(view.Map(), view.WayEdges(in, rest), Bot::Gait::eRun);
        line.insert(line.end(), back.begin(), back.end());
        line.push_back(Step::Until(Hunts(mHunter.mId, false)));
        lines.push_back(line);
    }
    return lines;
}

Cell Lure::EndCell(const View& view, std::size_t variant) const
{
    const std::vector<Cell> rests = Rests(view, In(view));
    return variant < rests.size() ? rests[variant] : -1;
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
