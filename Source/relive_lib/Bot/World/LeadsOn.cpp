#include "LeadsOn.hpp"
#include "Maps.hpp"
#include "NavGraph.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

std::vector<s32> LeadsOn::ExitsTo(const Bot::NavGraph& map, s32 level, s32 path)
{
    std::vector<s32> exits;
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(map.Exits()[i].mFeature)];
        if ((way.mDestPath == path && (level < 0 || way.mDestLevel == level)) || (way.mOnDestPath == path && (level < 0 || way.mOnDestLevel == level)))
        {
            exits.push_back(static_cast<s32>(i));
        }
    }
    return exits;
}

s32 LeadsOn::WhereHeComesIn(const Bot::NavFeature& out, const Bot::NavGraph& next)
{
    static const s32 kUnderTheDoor = 60; // search: a door's rectangle ends that far above its floor at most
    const bool well = out.mKind == Bot::FeatureKind::eWellExpress;
    const bool on = well && out.mOnDestPath == next.Input().mPath;
    for (const Bot::NavFeature& in : next.Input().mFeatures)
    {
        const bool aWell = in.mKind == Bot::FeatureKind::eWellExpress || in.mKind == Bot::FeatureKind::eWellLocal;
        const bool door = out.mKind == Bot::FeatureKind::eDoor && in.mKind == Bot::FeatureKind::eDoor && in.mA == out.mB;
        if (in.mCamera == (on ? out.mOnDestCamera : out.mDestCamera) && (door || (well && aWell && in.mB == (on ? out.mOnA : out.mA))))
        {
            return next.NodeAt((in.mX1 + in.mX2) / 2, in.mY2, in.mHalf, kUnderTheDoor);
        }
    }
    return -1;
}

bool LeadsOn::By(const Bot::NavFeature& out, const Bot::NavGraph& next, s32 level, s32 path)
{
    const s32 in = WhereHeComesIn(out, next);
    const std::vector<s32> on = ExitsTo(next, level, path);
    const auto there = [&](s32 cell) { return std::any_of(on.begin(), on.end(), [&](s32 exit) { return next.Exits()[static_cast<std::size_t>(exit)].mNode == cell; }); };
    std::vector<s32> edges;
    return in < 0 || next.FindPath(in, there, [](const Bot::NavEdge&) { return 1; }, edges); // (whatever is shut now: a lever may open it)
}

std::vector<s32> LeadsOn::WhereHeMayComeIn(const Bot::NavFeature& out, const Bot::NavGraph& next)
{
    std::vector<s32> cells;
    if (out.mKind != Bot::FeatureKind::ePathExit)
    {
        const s32 in = WhereHeComesIn(out, next);
        cells.insert(cells.end(), in >= 0 ? 1 : 0, in);
        return cells;
    }
    const std::vector<s32>& numbers = next.Input().mScreenNumbers;
    const auto its = std::find(numbers.begin(), numbers.end(), out.mDestCamera);
    for (std::size_t i = 0; its != numbers.end() && i < next.Nodes().size(); i++)
    {
        const Bot::NavNode& cell = next.Nodes()[i];
        if (!cell.mRide && next.CameraOf(cell.mX, cell.mY) == next.Input().mScreens[static_cast<std::size_t>(its - numbers.begin())])
        {
            cells.push_back(static_cast<s32>(i));
        }
    }
    return cells;
}

bool LeadsOn::OnlyRidden(const Bot::NavFeature& out, const Bot::NavGraph& next, s32 level, s32 path)
{
    if (!next.Input().mRide || next.Input().mGivesABeast)
    {
        return false;
    }
    const std::vector<s32> in = WhereHeMayComeIn(out, next);
    const std::vector<s32> on = ExitsTo(next, level, path);
    const auto there = [&](s32 cell) { return std::any_of(on.begin(), on.end(), [&](s32 exit) { return next.Exits()[static_cast<std::size_t>(exit)].mNode == cell; }); };
    // (on his own feet: nothing ridden but getting off, as WorldView::LineCost has it. Whatever is shut now: a lever may open it)
    const auto onFoot = [&next](const Bot::NavEdge& edge) {
        return edge.mKind == Bot::EdgeKind::eMount || (edge.mKind != Bot::EdgeKind::eDismount && next.Nodes()[static_cast<std::size_t>(edge.mFrom)].mRide) ? -1 : 1;
    };
    const auto leads = [&](const Bot::NavGraph::EdgeCost& cost) {
        std::vector<s32> edges;
        return std::any_of(in.begin(), in.end(), [&](s32 cell) { return next.FindPath(cell, there, cost, edges); });
    };
    return !leads(onFoot) && leads([](const Bot::NavEdge&) { return 1; });
}

std::vector<s32> LeadsOn::OnlyRiddenBeyond(BaseMap& map, const Bot::NavGraph& here, const std::vector<s32>& exits, const Route::Stop& stop)
{
    std::vector<s32> those;
    const std::unique_ptr<Bot::NavGraph> next = here.Input().mRide && stop.mAfterPath >= 0 ? Maps::OfAnother(map, stop.mNextLevel, stop.mNextPath) : nullptr;
    if (next != nullptr)
    {
        const s32 after = Maps::LevelOfAWayOut(*next, stop.mAfterLevel);
        std::copy_if(exits.begin(), exits.end(), std::back_inserter(those), [&](s32 exit) { return OnlyRidden(here.Input().mFeatures[static_cast<std::size_t>(here.Exits()[static_cast<std::size_t>(exit)].mFeature)], *next, after, stop.mAfterPath); });
    }
    return those;
}

std::vector<s32> LeadsOn::Sorted(BaseMap& map, const Bot::NavGraph& here, std::vector<s32> exits, const Route::Stop& stop)
{
    const std::unique_ptr<Bot::NavGraph> next = exits.size() > 1 && stop.mAfterPath >= 0 ? Maps::OfAnother(map, stop.mNextLevel, stop.mNextPath) : nullptr;
    if (next != nullptr)
    {
        const s32 after = Maps::LevelOfAWayOut(*next, stop.mAfterLevel);
        std::stable_partition(exits.begin(), exits.end(), [&](s32 exit) { return By(here.Input().mFeatures[static_cast<std::size_t>(here.Exits()[static_cast<std::size_t>(exit)].mFeature)], *next, after, stop.mAfterPath); });
    }
    return exits;
}

} // namespace BotCore
