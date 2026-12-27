#include "Owner.hpp"
#include "View.hpp"
#include <algorithm>

// The way out is open, and something else comes before he takes it: a Mudokon that is much nearer now, or he fills up. What the next path wants thrown he can not
// know, and there may be no way back out of it.
namespace BotCore {

// (on his screen: a Slog that is awake hunts him for good, from however far away)
static bool SomebodyHasHim(const View& view)
{
    const Cell here = view.CellOf(Who::Abe());
    const std::vector<u32>& calm = view.CalmSligs();
    return std::any_of(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return view.IsTrue(Hunts(hunter.mId)) && (here < 0 || hunter.mCell < 0 || view.ScreenOfCell(hunter.mCell) == view.ScreenOfCell(here)); }) ||
           std::any_of(view.Sligs().begin(), view.Sligs().end(), [&](const Sligger& slig) {
               return slig.mAlive && slig.mAwake && !slig.mHeld && view.OnScreenOf(slig) && std::find(calm.begin(), calm.end(), view.SligNumberOf(slig.mId)) == calm.end();
           });
}

// The next thing he does is leave, he has nothing to throw, and here is something that gives, not out of his reach. What he fetched may go into what lies before the very
// way out: then he goes again, as long as there is less left to throw at each time
bool Owner::FillsUpFirst(const View& view) const
{
    return mExitGoal && view.Targets().size() < mTargetsWhenFilled && mRunner && mRunner->NextLeaves() && !view.Givers().empty() && !view.IsTrue(Thrown(Throwing::eCarries)) && !SomebodyHasHim(view) &&
           std::none_of(mParked.begin(), mParked.end(), [](const Parked& parked) { return parked.mGoal.mFact == Thrown(Throwing::eCarries); });
}

// The way out on the beast was given up, and on foot he has got to the other one: what barred the first may be gone by now, and out there he is without it for good
bool Owner::LeavesTheBeast(const View& view) const
{
    return mExitGoal && !mRidesOnceMore && mRunner && mRunner->NextLeaves() && RidesInstead(view, mExit, mWaysOut);
}

void Owner::PutOffTheWayOut(const View& view)
{
    if (LeavesTheBeast(view))
    {
        mPort.Log("[core] about to walk out and leave the beast behind: the way out on it is asked once more");
        mRidesOnceMore = true;
        mExits = mWaysOut;
        NextExit(view);
        return;
    }
    if (const Parked* nearer = NearerNow(view))
    {
        TurnBackFor(*nearer);
        return;
    }
    if (WantsToLookBack(view))
    {
        mLookedBack = true;
        mPort.Log("[core] at the way out: " + std::to_string(mOpen) + " Mudokons are left behind, he goes for them once more");
        TryEverythingAgain(view, true);
        return;
    }
    // (its bell has brought it since the way out was chosen: he does not walk out and leave it behind)
    // (gone it needs no asking: the way out on it has no line then, and the next one is tried)
    if (RidesInstead(view, mExit, mExits))
    {
        mPort.Log("[core] the beast has come: out on it");
        mExits.push_back(mExit);
        NextExit(view);
        return;
    }
    if (FillsUpFirst(view))
    {
        mPort.Log("[core] the way out is open and he has nothing to throw: first what this path gives");
        mTargetsWhenFilled = view.Targets().size();
        mExits.insert(mExits.begin(), mExit);
        mExitGoal = false;
        mCurrent = Goal{Thrown(Throwing::eCarries)};
        Begin(view, mCurrent->mFact, mFind, true);
    }
}

} // namespace BotCore
