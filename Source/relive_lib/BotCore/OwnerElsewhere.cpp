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
