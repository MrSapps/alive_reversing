#include "RunOut.hpp"
#include "../Mudokons/Lead.hpp"
#include <algorithm>

namespace BotCore {

static const Bot::NavFeature& WayOut(const Bot::NavGraph& map, s32 exit)
{
    return map.Input().mFeatures[static_cast<std::size_t>(map.Exits()[static_cast<std::size_t>(exit)].mFeature)];
}

// The last floor is not walked to a cell of it: he runs on towards the way out until he has left
Lines RunOut::InputToPerform(const WorldView& view) const
{
    const Bot::NavGraph& map = view.Map();
    const Cell here = view.CellOf(Who::Abe());
    const std::vector<Cell> cells = Lead::CellsByWay(view, {PlaceKind::eExit, static_cast<u32>(mExit)});
    const std::vector<s32> way = here < 0 || cells.empty() ? std::vector<s32>() : view.WayEdges(here, cells[0], true);
    if (way.empty())
    {
        return {};
    }
    Line line = WayLine(map, way, Bot::Gait::eRun);
    if (line.back().mKind == Step::Kind::eMoveTo)
    {
        line.pop_back();
    }
    const Bot::NavFeature& out = WayOut(map, mExit);
    const bool left = (out.mX1 + out.mX2) / 2 < map.Nodes()[static_cast<std::size_t>(cells[0])].mX;
    line.push_back(Step::HoldUntil(Bot::Btn::eRun | (left ? Bot::Btn::eLeft : Bot::Btn::eRight), Left(mExit)));
    return {line};
}

void RunOut::Find(const WorldView& view, PossibleActions& offers)
{
    const Bot::NavGraph& map = view.Map();
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        const Cell cell = map.Exits()[i].mNode;
        const auto line = [&map](Cell at) { return map.Nodes()[static_cast<std::size_t>(at)].mLine; };
        const bool hunted = cell >= 0 && std::any_of(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return hunter.mCell >= 0 && line(hunter.mCell) == line(cell); });
        // (it needs nothing, so it is for where he stands: with no way from there it would be a plan that is none)
        if (hunted && WayOut(map, static_cast<s32>(i)).mKind == Bot::FeatureKind::ePathExit && !view.IsGone(map.Exits()[i].mFeature) && !RunOut(static_cast<s32>(i)).InputToPerform(view).empty())
        {
            offers.Add<RunOut>(static_cast<s32>(i));
        }
    }
}

} // namespace BotCore
