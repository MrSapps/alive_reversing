#include "Owner.hpp"
#include <algorithm>

// No plan from here is not no plan at all: what a way passes, and when, hangs on where it begins. Before the way out is given up he goes back to where he has
// stood on this path and plans anew from there, the last place first, each of them once: a search over places, not another go at the same one.
namespace BotCore {

void Owner::NoteWhereHeStands(const View& view)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here >= 0 && (mStood.empty() || mStood.back() != here) && std::find(mUsedUp.begin(), mUsedUp.end(), here) == mUsedUp.end())
    {
        mStood.erase(std::remove(mStood.begin(), mStood.end(), here), mStood.end());
        mStood.push_back(here);
    }
}

std::vector<Never::Stopper> Owner::StoppedBy(const View& view)
{
    std::vector<Never::Stopper> alive;
    for (const Never& never : mRunner ? mRunner->Nevers() : std::vector<Never>())
    {
        mStoppedBy.insert(mStoppedBy.end(), never.mStoppers.begin(), never.mStoppers.end());
    }
    for (const Never::Stopper& stopper : mStoppedBy)
    {
        const bool known = std::any_of(alive.begin(), alive.end(), [&stopper](const Never::Stopper& s) { return s.mTlv == stopper.mTlv; });
        if (stopper.mHurts > 0 && !known && view.ScreenOfCreature(stopper.mTlv) >= 0)
        {
            alive.push_back(stopper);
        }
    }
    return alive;
}

bool Owner::StandElsewhere(const View& view)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here >= 0)
    {
        mUsedUp.push_back(here);
    }
    while (!mStood.empty())
    {
        const Cell back = mStood.back();
        mStood.pop_back();
        if (std::find(mUsedUp.begin(), mUsedUp.end(), back) == mUsedUp.end() && view.WalkFrames(here, back) >= 0)
        {
            mPort.Log("[core] no plan from cell " + std::to_string(here) + ": back to cell " + std::to_string(back) + ", where he stood before");
            Begin(view, HoldsNobody(), mFind, false);
            mRunner->BeginToStandIn(view, back);
            mUsedUp.push_back(back);
            mElsewhere = true;
            return true;
        }
    }
    return false;
}

// He walked in: the walked-through way out on his screen, on a floor he can walk to it on, is the one he came by. (A door or a well he came out of is none of these:
// what lies beyond a door the hub's wishes say, and a well lands him where it likes)
s32 Owner::CameInBy(const View& view, const std::vector<s32>& exits)
{
    const Bot::NavGraph& map = view.Map();
    const Cell here = view.CellOf(Who::Abe());
    for (const s32 exit : here >= 0 ? exits : std::vector<s32>())
    {
        const Bot::NavExit& way = map.Exits()[static_cast<std::size_t>(exit)];
        const bool walked = map.Input().mFeatures[static_cast<std::size_t>(way.mFeature)].mKind == Bot::FeatureKind::ePathExit;
        if (walked && way.mNode >= 0 && view.ScreenOfCell(way.mNode) == view.ScreenOfCell(here) && view.WalkFrames(here, way.mNode) >= 0)
        {
            return exit;
        }
    }
    return -1;
}

} // namespace BotCore
