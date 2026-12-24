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

// The cells of his way to it, as far as the first of its floor on its screen: from another floor it may never see him (none: he has no way there)
std::vector<Cell> Lure::WayIn(const View& view, Bot::Gait gait) const
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || mHunter.mCell < 0)
    {
        return {};
    }
    const auto meets = [&](Cell cell) { return ScreenOf(view, cell) == ScreenOf(view, mHunter.mCell) && view.StretchOf(cell) == view.StretchOf(mHunter.mCell); };
    std::vector<Cell> way = {here};
    const std::vector<s32> edges = meets(here) ? std::vector<s32>() : view.WayEdges(here, mHunter.mCell, gait == Bot::Gait::eRun);
    for (std::size_t i = 0; i < edges.size() && !meets(way.back()); i++)
    {
        way.push_back(view.Map().Edges()[static_cast<std::size_t>(edges[i])].mTo);
    }
    return meets(way.back()) ? way : std::vector<Cell>();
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

// As far as the last cell before its screen, then on by the key until it is after him: how far that is it decides. Down from another floor he only waits there
Line Lure::GoIn(const View& view, const std::vector<Cell>& way, Bot::Gait gait) const
{
    const Cell last = way.size() > 1 ? way[way.size() - 2] : way[0];
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const bool walksIn = view.StretchOf(last) == view.StretchOf(way.back()) && last != way.back();
    const bool left = nodes[static_cast<std::size_t>(way.back())].mX < nodes[static_cast<std::size_t>(last)].mX;
    const bool byRun = gait == Bot::Gait::eRun;
    Line line = WayLine(view.Map(), view.WayEdges(way[0], walksIn ? last : way.back(), byRun), gait);
    line.push_back(walksIn ? Step::HoldUntil((byRun ? Bot::Btn::eRun : 0) | (left ? Bot::Btn::eLeft : Bot::Btn::eRight), Hunts(mHunter.mId)) : Step::Until(Hunts(mHunter.mId)));
    return line;
}

static const Bot::Gait kGaitsIn[] = {Bot::Gait::eRun, Bot::Gait::eWalk}; // (from a walk he turns at once, a run slides on)

// Each floor to rest on with each way in
std::vector<Lure::Way> Lure::Ways(const View& view) const
{
    std::vector<Way> ways;
    for (const Bot::Gait gait : kGaitsIn)
    {
        const std::vector<Cell> in = WayIn(view, gait);
        for (const Cell rest : in.empty() ? std::vector<Cell>() : Rests(view, in.back()))
        {
            ways.push_back({in, rest, gait});
        }
    }
    return ways;
}

Lines Lure::Do(const View& view) const
{
    Lines lines;
    for (const Way& way : Ways(view))
    {
        Line line = GoIn(view, way.mIn, way.mGait);
        const Line back = WayLine(view.Map(), view.WayEdges(way.mIn.back(), way.mRest, true), Bot::Gait::eRun);
        line.insert(line.end(), back.begin(), back.end());
        line.push_back(Step::Until(Hunts(mHunter.mId, false)));
        lines.push_back(line);
    }
    return lines;
}

Cell Lure::EndCell(const View& view, std::size_t variant) const
{
    const std::vector<Way> ways = Ways(view);
    return variant < ways.size() ? ways[variant].mRest : -1;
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
