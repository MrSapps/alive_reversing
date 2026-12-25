#include "Lure.hpp"
#include "../Line.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>

namespace BotCore {

static const s32 kTimesAWalk = 4;       // search: dearer than any way round it
static const std::size_t kRestsTried = 8; // search: the nearest floors to run back to (a portal that stands open brings some near that are far)

static s32 ScreenOf(const View& view, Cell cell)
{
    const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(cell)];
    return view.Map().CameraOf(node.mX, node.mY);
}

// The cells of his way to it, as far as the first of its floor on its screen: from another floor it may never see him (none: he has no way there)
std::vector<Cell> Lure::WayIn(const View& view, const Hunter& hunter, Bot::Gait gait)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || hunter.mCell < 0)
    {
        return {};
    }
    const auto meets = [&](Cell cell) { return ScreenOf(view, cell) == ScreenOf(view, hunter.mCell) && view.StretchOf(cell) == view.StretchOf(hunter.mCell); };
    std::vector<Cell> way = {here};
    const std::vector<s32> edges = meets(here) ? std::vector<s32>() : view.WayEdges(here, hunter.mCell, gait == Bot::Gait::eRun);
    for (std::size_t i = 0; i < edges.size() && !meets(way.back()); i++)
    {
        way.push_back(view.Map().Edges()[static_cast<std::size_t>(edges[i])].mTo);
    }
    return meets(way.back()) ? way : std::vector<Cell>();
}

// The nearest cell of each floor on another level than its own (what lies beyond a hole in its own is a jump away for it), the nearest floor first
// (a Slig is drawn off its screen: on it a Go has him already)
std::vector<Cell> Lure::Rests(const View& view, const Hunter& hunter, Cell in, bool offItsScreen)
{
    std::map<s32, std::pair<s32, Cell>> nearest; // the stretch of floor -> the frames there, the cell
    for (std::size_t i = 0; in >= 0 && i < view.Map().Nodes().size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        const s32 stretch = view.StretchOf(cell);
        const Bot::NavNode& node = view.Map().Nodes()[i];
        const bool sameLevel = std::abs(node.mY - view.Map().Nodes()[static_cast<std::size_t>(hunter.mCell)].mY) < Bot::NavGraph::GridStep(node.mHalf);
        const bool onIts = offItsScreen && ScreenOf(view, cell) == ScreenOf(view, hunter.mCell);
        const s32 frames = sameLevel || node.mRide || onIts ? -1 : view.WalkFrames(in, cell);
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

// As far as the last cell before its screen, on by the key until it is after him (how far that is it decides), and back
Line Lure::InAndBack(const View& view, const std::vector<Cell>& way, Bot::Gait gait) const
{
    const Cell last = way[way.size() - 2];
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const bool left = nodes[static_cast<std::size_t>(way.back())].mX < nodes[static_cast<std::size_t>(last)].mX;
    const bool byRun = gait == Bot::Gait::eRun;
    // (a Slig sees him as he comes on to its screen and shoots soon after: to the first cell of it and back at once, and the wait at the end says whether it came)
    Line line = WayLine(view.Map(), view.WayEdges(way[0], mSlig ? way.back() : last, byRun), gait);
    if (!mSlig)
    {
        line.push_back(Step::HoldUntil((byRun ? Bot::Btn::eRun : 0) | (left ? Bot::Btn::eLeft : Bot::Btn::eRight), Hunts(mHunter.mId)));
    }
    const Line back = WayLine(view.Map(), view.WayEdges(way.back(), mRest, true), Bot::Gait::eRun);
    line.insert(line.end(), back.begin(), back.end());
    return line;
}

// Down on to its floor from another one: it sees him there, and he runs on without a stop
Line Lure::DownAndOn(const View& view, Cell down, Bot::Gait gait) const
{
    std::vector<s32> edges = view.WayEdges(view.CellOf(Who::Abe()), down, gait == Bot::Gait::eRun);
    const std::vector<s32> on = view.WayEdges(down, mRest, true);
    edges.insert(edges.end(), on.begin(), on.end());
    return WayLine(view.Map(), edges, gait);
}

static const Bot::Gait kGaitsIn[] = {Bot::Gait::eRun, Bot::Gait::eWalk}; // (from a walk he turns at once, a run slides on)

Lines Lure::Do(const View& view) const
{
    Lines lines;
    for (const Bot::Gait gait : kGaitsIn)
    {
        const std::vector<Cell> in = WayIn(view, mHunter, gait);
        if (!in.empty())
        {
            const bool walksIn = in.size() > 1 && view.StretchOf(in[in.size() - 2]) == view.StretchOf(in.back());
            Line line = walksIn ? InAndBack(view, in, gait) : DownAndOn(view, in.back(), gait);
            line.push_back(Step::Until(Over()));
            lines.push_back(line);
        }
    }
    return lines;
}

s32 Lure::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost + mPlace;
}

void Lure::Find(const View& view, Offers& offers)
{
    for (const Hunter& hunter : view.Hunters())
    {
        if (hunter.mEatsMeat)
        {
            continue; // (Throw feeds it)
        }
        const std::vector<Cell> in = WayIn(view, hunter, Bot::Gait::eRun);
        s32 place = 0;
        for (const Cell rest : in.empty() ? std::vector<Cell>() : Rests(view, hunter, in.back(), false))
        {
            offers.Add<Lure>(hunter, rest, place++);
        }
    }
    for (const Sligger& slig : view.Sligs())
    {
        const Hunter as{slig.mId, slig.mGuid, slig.mFloorCell, false};
        const std::vector<Cell> in = slig.mChases && slig.mAlive && slig.mAwake && !slig.mHeld ? WayIn(view, as, Bot::Gait::eRun) : std::vector<Cell>();
        s32 place = 0;
        for (const Cell rest : in.empty() ? std::vector<Cell>() : Rests(view, as, in.back(), true))
        {
            offers.Add<Lure>(slig, rest, place++);
        }
    }
}

} // namespace BotCore
