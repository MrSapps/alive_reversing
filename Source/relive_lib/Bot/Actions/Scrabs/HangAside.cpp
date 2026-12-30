#include "HangAside.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kTimesAWalk = 3;            // search: dearer than any way round it
static const std::size_t kLedgesTried = 4;   // search: the ledges nearest to him

// He climbs up where it can see him, lets himself down again as it is after him (or hangs there at once), and is up when it is below. Up he comes by the map's way or by the hoist itself:
// the map's way may lead along the hunter's floor, and by the hoist he comes from below and is a step from where he hangs (Mudanchee's path 5)
Lines HangAside::InputToPerform(const WorldView& view) const
{
    const Bot::NavEdge& up = view.Map().Edges()[static_cast<std::size_t>(mHoist)];
    const Cell here = view.CellOf(Who::Abe());
    const Line over = {Step::Until(SligOnFloorOf(mHunter.mId, up.mFrom)), Step::HoldUntil(Bot::Btn::eUp, ComesUpOn(up.mTo)), Step::Until(OnFloorOf(up.mTo))};
    const std::vector<s32> toFoot = here == up.mFrom ? std::vector<s32>() : view.WayEdges(here, up.mFrom, true);
    const bool comesToFoot = here == up.mFrom || !toFoot.empty();
    std::vector<s32> byTheHoist = toFoot;
    byTheHoist.push_back(mHoist);
    const std::vector<s32> toTop = here == up.mTo ? std::vector<s32>() : view.WayEdges(here, up.mTo, true);
    std::vector<std::vector<s32>> ways(here == up.mTo || !toTop.empty() ? 1 : 0, toTop);
    ways.insert(ways.end(), here != up.mTo && comesToFoot && toTop != byTheHoist ? 1 : 0, byTheHoist);
    Lines lines;
    for (const std::vector<s32>& way : ways)
    {
        Line line = WayLine(view.Map(), way, Bot::Gait::eRun);
        line.insert(line.end(), {Step::Until(Hunts(mHunter.mId)), Step::HoldUntil(Bot::Btn::eDown, HangsBy(up.mTo))});
        line.insert(line.end(), over.begin(), over.end());
        lines.push_back(line);
    }
    if (comesToFoot)
    {
        Line line = WayLine(view.Map(), toFoot, Bot::Gait::eRun);
        line.push_back(Step::HoldUntil(Bot::Btn::eUp, HangsBy(up.mTo)));
        line.insert(line.end(), over.begin(), over.end());
        lines.push_back(line);
    }
    return lines;
}

s32 HangAside::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost;
}

void HangAside::Find(const WorldView& view, PossibleActions& offers)
{
    const Cell here = view.CellOf(Who::Abe());
    const std::vector<s32> frames = here < 0 || view.Hunters().empty() ? std::vector<s32>() : view.FramesFrom(here);
    for (const Hunter& hunter : frames.empty() ? std::vector<Hunter>() : view.Hunters())
    {
        std::vector<std::pair<s32, s32>> ledges; // the frames to its foot, the hoist
        for (std::size_t i = 0; hunter.mComesOver && hunter.mCell >= 0 && i < view.Map().Edges().size(); i++)
        {
            const Bot::NavEdge& edge = view.Map().Edges()[i];
            const s32 to = edge.mKind == Bot::EdgeKind::eHoistUp && view.FloorOf(edge.mTo) == view.FloorOf(hunter.mCell) ? frames[static_cast<std::size_t>(edge.mFrom)] : -1;
            if (to >= 0 && !WorldView::GoesThroughAThing(to))
            {
                ledges.push_back({to, static_cast<s32>(i)});
            }
        }
        std::sort(ledges.begin(), ledges.end());
        for (std::size_t i = 0; i < std::min(ledges.size(), kLedgesTried); i++)
        {
            offers.Add<HangAside>(hunter, ledges[i].second, view.Map().Edges()[static_cast<std::size_t>(ledges[i].second)].mTo);
        }
    }
}

} // namespace BotCore
