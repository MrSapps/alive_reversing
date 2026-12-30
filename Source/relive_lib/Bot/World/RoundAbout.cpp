#include "RoundAbout.hpp"
#include "Maps.hpp"
#include "NavGraph.hpp"
#include "../../BaseMap.hpp"
#include "../../BinaryPath.hpp"
#include "../../SwitchStates.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kBarred = 10000;   // search: past what bars the way only when there is no way round it
static const s32 kUnderALever = 60; // search: a lever's rectangle ends that far above its floor at most

using Goes = std::function<bool(const Bot::NavEdge&)>;

static bool Leads(const Bot::NavGraph& map, s32 from, const std::vector<s32>& to, const Goes& goes)
{
    std::vector<s32> edges;
    return from >= 0 && map.FindPath(from, [&to](s32 cell) { return std::find(to.begin(), to.end(), cell) != to.end(); }, [&goes](const Bot::NavEdge& edge) { return goes(edge) ? 1 : -1; }, edges);
}

static std::vector<s32> CellsOfExits(const Bot::NavGraph& map, s32 level, s32 path)
{
    std::vector<s32> cells;
    for (const s32 exit : LeadsOn::ExitsTo(map, level, path))
    {
        cells.push_back(map.Exits()[static_cast<std::size_t>(exit)].mNode);
    }
    return cells;
}

RoundAbout::Errand RoundAbout::Before(const Bot::NavGraph& here, const std::vector<s32>& exits, const Bot::NavGraph& next, s32 afterLevel, s32 afterPath, const std::vector<Pull>& levers, const std::function<s32(s32)>& switchIs)
{
    const auto comesIn = [&](s32 exit) { return LeadsOn::WhereHeComesIn(here.Input().mFeatures[static_cast<std::size_t>(here.Exits()[static_cast<std::size_t>(exit)].mFeature)], next); };
    s32 switchId = 0;
    s32 value = 0;
    const auto isShut = [&](const Bot::NavEdge& edge) { return next.Condition(edge, &switchId, &value, false) && switchId > 1 && switchIs(switchId) != value; };
    const std::vector<s32> on = CellsOfExits(next, afterLevel, afterPath);
    const s32 in = exits.size() < 2 ? -1 : comesIn(exits[0]);
    std::vector<s32> way;
    if (in < 0 || !next.FindPath(in, [&on](s32 cell) { return std::find(on.begin(), on.end(), cell) != on.end(); }, [&](const Bot::NavEdge& edge) { return isShut(edge) ? kBarred : 1; }, way))
    {
        return {};
    }
    for (const s32 at : way)
    {
        const Bot::NavEdge& edge = next.Edges()[static_cast<std::size_t>(at)];
        if (!isShut(edge))
        {
            continue;
        }
        const s32 wanted = switchId;
        const s32 open = value;
        // (from this piece a lever may be got to past other things that are shut: that is for the plan there)
        const Goes notByIt = [&](const Bot::NavEdge& e) { return !(isShut(e) && switchId == wanted); };
        const Goes asItIs = [&](const Bot::NavEdge& e) { return !isShut(e); };
        std::vector<s32> stands;
        std::for_each(levers.begin(), levers.end(), [&](const Pull& lever) { lever.mSwitch == wanted && lever.mCell >= 0 ? stands.push_back(lever.mCell) : void(); });
        if (stands.empty() || Leads(next, in, stands, notByIt))
        {
            continue;
        }
        const std::vector<s32> back = CellsOfExits(next, -1, here.Input().mPath);
        for (const s32 exit : exits)
        {
            const s32 there = comesIn(exit);
            if (std::any_of(stands.begin(), stands.end(), [&](s32 stand) { return Leads(next, there, {stand}, asItIs) && Leads(next, stand, back, asItIs); }))
            {
                return {exit, wanted, open};
            }
        }
    }
    return {};
}

std::vector<RoundAbout::Pull> RoundAbout::LeversOf(BaseMap& map, const Bot::NavGraph& next)
{
    std::vector<Pull> levers;
    for (auto& camera : map.GetPathResourceBlockPtr(static_cast<u32>(next.Input().mPath))->GetCameras())
    {
        for (const auto& tlv : camera->mTlvs.mTlvs)
        {
            if (tlv->mTlvType == ReliveTypes::eLever)
            {
                const auto& lever = static_cast<const relive::Path_Lever&>(*tlv);
                levers.push_back({next.NodeAt((lever.mTopLeftX + lever.mBottomRightX) / 2, lever.mBottomRightY, lever.mScale == relive::reliveScale::eHalf, kUnderALever), static_cast<s32>(lever.mSwitchId)});
            }
        }
    }
    return levers;
}

bool RoundAbout::Begins(BaseMap& map, const Bot::NavGraph& here, const std::string& level, const Route::Stop& stop, Route& route, const std::function<void(const std::string&)>& log)
{
    const std::vector<s32> exits = mErrand.mExit < 0 && stop.mNextPath >= 0 && stop.mAfterPath >= 0 ? LeadsOn::Sorted(map, here, LeadsOn::ExitsTo(here, -1, stop.mNextPath), stop) : std::vector<s32>();
    const std::unique_ptr<Bot::NavGraph> next = exits.size() > 1 ? Maps::OfAnother(map, stop.mNextLevel, stop.mNextPath) : nullptr;
    const Errand errand = next ? Before(here, exits, *next, Maps::LevelOfAWayOut(*next, stop.mAfterLevel), stop.mAfterPath, LeversOf(map, *next), [](s32 id) { return SwitchStates_Get(id); }) : Errand();
    const std::pair<std::string, s32> name = {level + "/" + std::to_string(stop.mNextPath), errand.mSwitch};
    if (errand.mExit < 0 || std::find(mDone.begin(), mDone.end(), name) != mDone.end() || !route.GoesRoundBy(level, stop.mNextPath, here.Input().mPath))
    {
        return false;
    }
    mDone.push_back(name);
    mErrand = errand;
    mFrom = here.Input().mPath;
    mIn = stop.mNextPath;
    log("[core] the way on in path " + std::to_string(mIn) + " wants switch " + std::to_string(errand.mSwitch) + " " + std::to_string(errand.mValue) + ", and its lever is behind another door from here: there first, and back");
    return true;
}

std::vector<s32> RoundAbout::Exits(s32 path, std::vector<s32> exits) const
{
    return mErrand.mExit >= 0 && path == mFrom ? std::vector<s32>{mErrand.mExit} : exits;
}

Order::Wish RoundAbout::WantedIn(s32 path) const
{
    Order::Wish wish;
    if (mErrand.mExit >= 0 && path == mIn)
    {
        wish.mGoal = SwitchIs(mErrand.mSwitch, mErrand.mValue);
        wish.mText = "switch " + std::to_string(mErrand.mSwitch) + " " + std::to_string(mErrand.mValue) + " (the way on through another door of this path wants it)";
        wish.mAfterPeople = true;
    }
    return wish;
}

void RoundAbout::Left(s32 path)
{
    mErrand = path == mIn ? Errand() : mErrand;
}

} // namespace BotCore
