#include "Ambush.hpp"
#include "../Hang.hpp"
#include "../Line.hpp"
#include <algorithm>
#include <map>

namespace BotCore {

static const s32 kTimesAWalk = 3;          // search: dearer than a way round it, cheaper than a Lure
static const std::size_t kHidesTried = 4;  // search: the ledges, and as many floors
static const s32 kABeat = 1200;            // search: the turns a Slig is given to come by

static s32 FramesOf(const View& view, const std::vector<s32>& way)
{
    s32 frames = 0;
    for (const s32 edge : way)
    {
        frames += view.Map().Edges()[static_cast<std::size_t>(edge)].mCost;
    }
    return frames;
}

std::vector<std::vector<s32>> Ambush::Hides(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    std::vector<std::pair<s32, std::vector<s32>>> ledges;
    std::map<s32, std::pair<s32, Cell>> floors; // the stretch of floor -> the frames there, its nearest cell
    for (std::size_t i = 0; here >= 0 && i < view.Map().Nodes().size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        const std::vector<s32> toLedge = Hang::WayTo(view, here, cell, true);
        if (!toLedge.empty())
        {
            ledges.push_back({FramesOf(view, toLedge), toLedge});
        }
        const s32 stretch = view.StretchOf(cell);
        const s32 frames = stretch == view.StretchOf(mFloor) || view.Map().Nodes()[i].mRide ? -1 : view.WalkFrames(here, cell);
        if (frames >= 0 && (floors.count(stretch) == 0 || frames < floors[stretch].first))
        {
            floors[stretch] = {frames, cell};
        }
    }
    std::sort(ledges.begin(), ledges.end());
    std::vector<std::pair<s32, Cell>> nearest;
    std::transform(floors.begin(), floors.end(), std::back_inserter(nearest), [](const auto& floor) { return floor.second; });
    std::sort(nearest.begin(), nearest.end());
    std::vector<std::vector<s32>> ways;
    for (std::size_t i = 0; i < std::min(ledges.size(), kHidesTried); i++)
    {
        ways.push_back(ledges[i].second);
    }
    for (std::size_t i = 0; i < std::min(nearest.size(), kHidesTried); i++)
    {
        ways.push_back(view.WayEdges(here, nearest[i].second, true));
    }
    return ways;
}

Lines Ambush::Do(const View& view) const
{
    Lines lines;
    for (const std::vector<s32>& way : Hides(view))
    {
        Line line = WayLine(view.Map(), way, Bot::Gait::eRun);
        if (!line.empty() && line.back().mKind == Step::Kind::eEdge)
        {
            line.back().mHangs = Hang::EndsOnALedge(view.Map(), way.back());
        }
        line.push_back(Step::Until(Dead(mSlig), kABeat));
        lines.push_back(line);
    }
    return lines;
}

s32 Ambush::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost;
}

void Ambush::Find(const View& view, Offers& offers)
{
    for (const Sligger& slig : view.Sligs())
    {
        for (const Bomb& bomb : view.Bombs())
        {
            const auto itsFloor = [&](Cell cell) { return view.StretchOf(cell) == view.StretchOf(slig.mFloorCell); };
            if (slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0 && std::any_of(bomb.mStands.begin(), bomb.mStands.end(), itsFloor))
            {
                offers.Add<Ambush>(slig, bomb.mId);
            }
        }
    }
}

} // namespace BotCore
