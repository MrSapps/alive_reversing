#include "Owner.hpp"
#include <algorithm>

// No plan from here is not no plan at all: what a way passes, and when, hangs on where it begins. Before the way out is given up he goes back to where he has
// stood on this path and plans anew from there, the last place first, each of them once: a search over places, not another go at the same one.
namespace BotCore {

void Owner::NoteWhereHeStands(const WorldView& view)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here >= 0 && (mStood.empty() || mStood.back() != here) && std::find(mUsedUp.begin(), mUsedUp.end(), here) == mUsedUp.end())
    {
        mStood.erase(std::remove(mStood.begin(), mStood.end(), here), mStood.end());
        mStood.push_back(here);
    }
}

std::vector<Never::Stopper> Owner::StoppedBy(const WorldView& view, bool things)
{
    std::vector<Never::Stopper> alive;
    for (const Never& never : mRunner ? mRunner->Nevers() : std::vector<Never>())
    {
        mStoppedBy.insert(mStoppedBy.end(), never.mStoppers.begin(), never.mStoppers.end());
    }
    for (const Never::Stopper& stopper : mStoppedBy)
    {
        if (stopper.mHurts == 0 || (!things && view.ScreenOfCreature(stopper.mTlv) < 0))
        {
            continue;
        }
        const auto known = std::find_if(alive.begin(), alive.end(), [&stopper](const Never::Stopper& s) { return s.mTlv == stopper.mTlv; });
        if (known == alive.end())
        {
            alive.push_back(stopper);
            continue;
        }
        known->mSaid = std::max(known->mSaid, stopper.mSaid);
    }
    return alive;
}

bool Owner::StandElsewhere(const WorldView& view)
{
    const Cell here = view.CellOf(Who::Abe());
    const bool first = here >= 0 && std::find(mUsedUp.begin(), mUsedUp.end(), here) == mUsedUp.end();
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
            mRunner->GoAndStandIn(back); // (with what is learned)
            mUsedUp.push_back(back);
            mElsewhere = true;
            mGivenUpIn = here;
            return true;
        }
    }
    // (he has come through a door there is no way back by, on the way to the last of them, and another was given up on the far side of it: from here that is another matter)
    if (first && std::any_of(mWaysOutFailedIn.begin(), mWaysOutFailedIn.end(), [&](Cell cell) { return cell >= 0 && view.WalkFrames(here, cell) < 0; }))
    {
        mPort.Log("[core] no plan from cell " + std::to_string(here) + ", but a way out was given up where he can not get back to: all of them once more from here");
        TryEverythingAgain(view, true);
        return true;
    }
    return false;
}

// From wherever he is now: a way back that failed half way is another place too, and may have done what a way out wanted. Those left behind first: what was in the way
// to them comes and goes (a ball, a Slig on its beat). Not where he has not got away from the place they were given up in
void Owner::TryEverythingAgain(const WorldView& view, bool elsewhere)
{
    mElsewhere = false;
    mBegunIn != mPort.Frame() ? mRunner->ForgetNevers() : void(); // (they were said where he stood before)
    mWaysOutFailedIn.clear();
    mExits = mWaysOut;
    if (Wanted(view).empty() || !elsewhere)
    {
        NextExit(view);
        return;
    }
    Unpark([](const Goal&) { return true; });
    mTimesParked.clear();
    mExitGoal = false;
    mCurrent.reset();
}

// He walked in: the walked-through way out on his screen, on a floor he can walk to it on, is the one he came by. (A door or a well he came out of is none of these:
// what lies beyond a door the hub's wishes say, and a well lands him where it likes)
s32 Owner::CameInBy(const WorldView& view, const std::vector<s32>& exits)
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

// The Slig can get to where it shoots one of those that stopped the tries, or is one of them itself
static bool ReachesOneOf(const WorldView& view, const Sligger& slig, const std::vector<Never::Stopper>& stoppers)
{
    const auto stopped = [&stoppers](u32 number) { return std::any_of(stoppers.begin(), stoppers.end(), [number](const Never::Stopper& s) { return NumberOfGuid(s.mTlv) == number; }); };
    const auto shoots = [&view, &slig](u32 id) { return view.WalksTo(slig, {PlaceKind::eShootFrom, id}); };
    return stopped(slig.StopperKey()) || std::any_of(view.Sligs().begin(), view.Sligs().end(), [&](const Sligger& other) { return other.mAlive && stopped(other.StopperKey()) && shoots(other.mId); }) ||
           std::any_of(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return stopped(NumberOfGuid(hunter.mGuid)) && shoots(hunter.mId); }) ||
           std::any_of(view.Kennels().begin(), view.Kennels().end(), [&](const Kennel& kennel) { return stopped(NumberOfGuid(kennel.mGuid)) && shoots(kennel.mId); });
}

// Nobody of those left can be got to past who stopped him: before the way out he takes over a Slig that can deal with one of them, the cheapest to get first. What it is worth
// is done while he holds it (OwnerWorth.cpp), and then those left are gone for again. Each Slig once until another Mudokon is saved
bool Owner::ArmsHimself(const WorldView& view)
{
    if (!mSaves || mOpen == 0 || !view.IsTrue(HoldsNobody()))
    {
        return false;
    }
    const std::vector<Never::Stopper> stoppers = StoppedBy(view);
    PossibleActions probe;
    mFind(view, probe);
    s32 best = -1;
    u32 chosen = 0;
    for (const Sligger& slig : view.Sligs())
    {
        if (slig.mAlive && mTakenToArm.count(slig.mId) == 0 && ReachesOneOf(view, slig, stoppers))
        {
            const Bot::Goap::Plan plan = Plan().Make(view, {Holds(slig.mId)}, probe, {});
            chosen = plan.mFound && (best < 0 || plan.mCost < best) ? slig.mId : chosen;
            best = chosen == slig.mId ? plan.mCost : best;
        }
    }
    if (best < 0)
    {
        return false;
    }
    mTakenToArm.insert(chosen);
    mCurrent = Goal{Holds(chosen)};
    mPort.Log("[core] nobody left can be got to: Slig#" + std::to_string(chosen) + " is gone for, to clear the way");
    Begin(view, mCurrent->mFact, mFind, true);
    return true;
}

} // namespace BotCore
