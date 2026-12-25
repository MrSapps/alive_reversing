#include "WaitOut.hpp"
#include "../Hang.hpp"
#include "../Line.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kDearest = 8;            // search: many times a walk: every other thing that changes it is tried first
static const s32 kRounds = 1200;          // search: the turns it is given to be another
static const std::size_t kHidesTried = 4; // search: the nearest ledges and shadows
static const Bot::Gait kGaits[] = {Bot::Gait::eRun, Bot::Gait::eSneak}; // (a run is heard)

// The cells of his screen he can hide in: those with a ledge to hang from, and the shadows; the nearest first
static std::vector<Cell> Hides(const View& view, Cell here)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const auto screen = [&](Cell cell) { return view.Map().CameraOf(nodes[static_cast<std::size_t>(cell)].mX, nodes[static_cast<std::size_t>(cell)].mY); };
    std::vector<std::pair<s32, Cell>> found;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        if (cell == here || screen(cell) != screen(here) || nodes[i].mRide)
        {
            continue;
        }
        const s32 frames = view.WalkFrames(here, cell);
        if (frames >= 0 && (view.InShadow(cell) || !Hang::WayTo(view, here, cell, true).empty()))
        {
            found.push_back({frames, cell});
        }
    }
    std::sort(found.begin(), found.end());
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < std::min(found.size(), kHidesTried); i++)
    {
        cells.push_back(found[i].second);
    }
    return cells;
}

Lines WaitOut::Do(const View& view) const
{
    const Step until = Step::Until(Another(mStopper), kRounds);
    Lines lines = {{until}};
    const Cell here = view.CellOf(Who::Abe());
    for (const Cell hide : here < 0 ? std::vector<Cell>() : Hides(view, here))
    {
        const std::vector<s32> toLedge = Hang::WayTo(view, here, hide, true);
        for (const Bot::Gait gait : kGaits)
        {
            Line line = WayLine(view.Map(), toLedge.empty() ? view.WayEdges(here, hide, gait == Bot::Gait::eRun) : toLedge, gait);
            if (!toLedge.empty() && !line.empty() && line.back().mKind == Step::Kind::eEdge)
            {
                line.back().mHangs = true;
            }
            line.push_back(until);
            lines.push_back(line);
        }
    }
    return lines;
}

s32 WaitOut::Cost(const Bot::NavGraph&) const
{
    return kDearest * kRoughCost;
}

void WaitOut::Find(const View& view, Offers& offers)
{
    for (const u32 stopper : view.Stoppers())
    {
        offers.Add<WaitOut>(stopper);
    }
}

} // namespace BotCore
