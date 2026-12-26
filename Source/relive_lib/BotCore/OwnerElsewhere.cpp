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

Bot::Answer::Stop Owner::WhoEndsHim(const std::vector<Never>& nevers)
{
    Bot::Answer::Stop by;
    s32 most = 0;
    for (const Never& never : nevers)
    {
        for (const Never::Stopper& stopper : never.mStoppers)
        {
            if (stopper.mHurts > most)
            {
                most = stopper.mHurts;
                by.mBy = stopper.mType;
                by.mById = stopper.mGuid;
                by.mByTlv = stopper.mTlv;
            }
        }
    }
    return by;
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

} // namespace BotCore
