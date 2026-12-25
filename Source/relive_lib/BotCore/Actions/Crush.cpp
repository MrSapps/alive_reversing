#include "Crush.hpp"
#include "Throw.hpp"
#include "../Line.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kTimesAWalk = 5;         // search: dearer than a Lure
static const std::size_t kCellsIn = 12;   // search: the cells of its floor about it that he goes in to, every other one

static void Append(Line& line, const Line& more)
{
    line.insert(line.end(), more.begin(), more.end());
}

// In to that cell at a run and back over the switch at a run; chased: he first stands near the edge of its screen until it is after him
Line Crush::Drawn(const View& view, Cell in, bool chased) const
{
    const Bot::NavGraph& map = view.Map();
    Line line = WayLine(map, view.WayEdges(view.CellOf(Who::Abe()), in, true), Bot::Gait::eRun);
    const std::vector<s32> back = view.WayEdges(in, mPlate.mBeyond, true);
    auto leaves = back.begin();
    if (chased)
    {
        // (the last cell of a screen is the next one's first to the game: he waits a cell short of it)
        leaves = std::find_if(back.begin(), back.end(), [&](s32 edge) { return view.ScreenOfCell(map.Edges()[static_cast<std::size_t>(edge)].mTo) != view.ScreenOfCell(in); });
        if (leaves == back.end())
        {
            return {}; // (the switch is on its screen: there is no edge to stand by)
        }
        leaves -= leaves != back.begin() ? 1 : 0;
        Append(line, WayLine(map, std::vector<s32>(back.begin(), leaves), Bot::Gait::eRun));
        line.push_back(Step::Until(Hunts(mHunter.mId)));
    }
    Append(line, WayLine(map, std::vector<s32>(leaves, back.end()), Bot::Gait::eRun));
    line.push_back(Step::Until(Dead(mHunter.mId)));
    return line;
}

Lines Crush::Do(const View& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || mHunter.mCell < 0)
    {
        return {};
    }
    const Step dead = Step::Until(Dead(mHunter.mId));
    const s32 toBeyond = here == mPlate.mBeyond ? 0 : view.WalkFrames(here, mPlate.mBeyond);
    if (view.IsTrue(Hunts(mHunter.mId)) && toBeyond >= 0 && toBeyond < view.WalkFrames(here, mPlate.mBefore))
    {
        lines.push_back(here == mPlate.mBeyond ? Line{Step::MoveTo(mPlate.mOn), dead} : Line{Step::MoveTo(mPlate.mBeyond, Bot::Gait::eRun), Step::MoveTo(mPlate.mOn), dead});
    }
    const std::vector<Cell> about = Throw::CellsOfFloor(view, mHunter.mCell, kCellsIn);
    const s32 step = 2 * Bot::NavGraph::GridStep(view.Map().Nodes()[static_cast<std::size_t>(mHunter.mCell)].mHalf);
    for (const bool chased : {true, false})
    {
        for (const Cell in : about)
        {
            const s32 off = std::abs(view.Map().Nodes()[static_cast<std::size_t>(in)].mX - view.Map().Nodes()[static_cast<std::size_t>(mHunter.mCell)].mX);
            if (off % step != 0 || view.ScreenOfCell(in) != view.ScreenOfCell(mHunter.mCell) || (in != here && view.WalkFrames(here, in) < 0))
            {
                continue;
            }
            if (const Line line = Drawn(view, in, chased); !line.empty())
            {
                lines.push_back(line);
            }
        }
    }
    return lines;
}

s32 Crush::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost + mPlace;
}

void Crush::Find(const View& view, Offers& offers)
{
    for (const Hunter& hunter : view.Hunters())
    {
        std::vector<std::pair<s32, std::size_t>> near; // the frames from it to the switch, the switch
        for (std::size_t i = 0; hunter.mCell >= 0 && i < view.Plates().size(); i++)
        {
            const s32 before = view.WalkFrames(hunter.mCell, view.Plates()[i].mBefore);
            const s32 beyond = view.WalkFrames(hunter.mCell, view.Plates()[i].mBeyond);
            if (before >= 0 && (beyond < 0 || before < beyond))
            {
                near.push_back({before, i});
            }
        }
        std::sort(near.begin(), near.end());
        for (std::size_t i = 0; i < near.size(); i++)
        {
            offers.Add<Crush>(hunter, view.Plates()[near[i].second], static_cast<s32>(i));
        }
    }
}

} // namespace BotCore
