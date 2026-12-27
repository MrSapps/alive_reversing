#include "LeadApart.hpp"
#include "Lead.hpp"
#include "../Line.hpp"
#include <algorithm>
#include <iterator>
#include <set>

namespace BotCore {

static const std::size_t kFloorsTried = 4; // search: the floors that hear him, the one he is soonest on first
static const s32 kTimesALead = 3;          // search: to lead it with him, and to chant from its own floor, comes first

Facts LeadApart::Leaves(const View& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom({PlaceKind::eChantFar, mPortal}))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

// One cell of each floor, the nearest: which of the floors he can stay on the game says
static std::vector<Cell> NearestOfEachFloor(const View& view, Place place)
{
    std::set<s32> floors;
    std::vector<Cell> cells;
    for (const Cell cell : Lead::CellsByWay(view, place))
    {
        if (cells.size() < kFloorsTried && floors.insert(view.StretchOf(cell)).second)
        {
            cells.push_back(cell);
        }
    }
    return cells;
}

Lines LeadApart::Do(const View& view) const
{
    const Line call = {Step::Say(Speak::eHello), Step::Until(Answered(mMud)), Step::SayTo(Speak::eFollowMe, mMud), Step::Until(Following(mMud))};
    Lines lines;
    for (const Cell cell : NearestOfEachFloor(view, {PlaceKind::eChantFar, mPortal}))
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            const Line way = WayLine(view.Map(), view.WayEdges(view.CellOf(Who::Abe()), cell, gait == Bot::Gait::eRun), gait);
            lines.push_back(call);
            lines.back().insert(lines.back().end(), way.begin(), way.end());
            lines.back().push_back(Step::Until(StandsBy(mMud, mPortal)));
        }
    }
    return lines;
}

std::string LeadApart::Text() const
{
    return "Lead Mudokon#" + std::to_string(mMud) + " to portal#" + std::to_string(mPortal) + " from another floor";
}

void LeadApart::Find(const View& view, Offers& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        for (const Portal& portal : view.Portals())
        {
            if (!mud.mAlive || mud.mRescuedNow || mud.mWalksOn || mud.mCell < 0 || portal.mFarChantCells.empty())
            {
                continue;
            }
            std::set<s32> stretches;
            std::transform(portal.mChantCells.begin(), portal.mChantCells.end(), std::inserter(stretches, stretches.end()), [&view](Cell cell) { return view.StretchOf(cell); });
            const s32 frames = portal.mChantCells.empty() ? 0 : std::max(0, view.WalkFrames(mud.mCell, portal.mChantCells.front()));
            for (const s32 stretch : stretches)
            {
                offers.Add<LeadApart>(mud.mId, portal.mId, stretch, kTimesALead * kRoughCost + frames);
            }
        }
    }
}

} // namespace BotCore
