#include "Owner.hpp"
#include "../World/WorldView.hpp"
#include <algorithm>

// The way out is open, and something else comes before he takes it: a Mudokon that is much nearer now, or he fills up. What the next path wants thrown he can not
// know, and there may be no way back out of it.
namespace BotCore {

// (on his screen: a Slog that is awake hunts him for good, from however far away)
static bool SomebodyHasHim(const WorldView& view)
{
    const Cell here = view.CellOf(Who::Abe());
    const std::vector<u32>& calm = view.CalmSligs();
    return std::any_of(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return view.IsTrue(Hunts(hunter.mId)) && (here < 0 || hunter.mCell < 0 || view.ScreenOfCell(hunter.mCell) == view.ScreenOfCell(here)); }) ||
           std::any_of(view.Sligs().begin(), view.Sligs().end(), [&](const Sligger& slig) {
               return slig.mAlive && slig.mAwake && !slig.mHeld && view.OnScreenOf(slig) && std::find(calm.begin(), calm.end(), view.SligNumberOf(slig.mId)) == calm.end();
           });
}

// What he wants of a giver before he leaves: something to throw, or two of three of what one here gives at a take (no fact: nothing). With that many on him he goes on: to throw it all away
// for a few more costs time, and what lies on the way to the giver costs some of it
static const s32 kPartHeMayLack = 3; // search: one of three (as many as a path took that he came into with too few)
static Fact MoreToThrow(const WorldView& view)
{
    s32 most = 0;
    std::for_each(view.Givers().begin(), view.Givers().end(), [&most](const Giver& giver) { most = std::max(most, giver.mGives); });
    const Fact wanted = view.IsTrue(Thrown(Throwing::eCarries)) ? CarriesSoMany(static_cast<u32>(most - most / kPartHeMayLack)) : Thrown(Throwing::eCarries);
    return most > (view.IsTrue(Thrown(Throwing::eCarries)) ? 1 : 0) && !view.IsTrue(wanted) ? wanted : Fact();
}

// The way out leads into another level: the game empties his pockets at that door (both games, Abe as the level has changed), so nothing taken here is his any more
static bool LeavesTheLevel(const WorldView& view, s32 exit)
{
    const Bot::NavInput& in = view.Map().Input();
    const Bot::NavFeature& way = in.mFeatures[static_cast<std::size_t>(view.Map().Exits()[static_cast<std::size_t>(exit)].mFeature)];
    const bool on = way.mSwitch > 1 && way.mOnDestLevel >= 0 && view.IsTrue(SwitchIs(way.mSwitch, 1)); // (a well leads elsewhere with its switch on)
    const s32 to = on ? way.mOnDestLevel : way.mDestLevel;
    return in.mLevel >= 0 && to >= 0 && to != in.mLevel;
}

// The next thing he does is leave, he has little or nothing to throw, and what gives more is not out of his reach. What he fetched may go into what lies before the very
// way out: then he goes again, as long as there is less left to throw at each time
bool Owner::FillsUpFirst(const WorldView& view) const
{
    const Fact more = MoreToThrow(view);
    return mExitGoal && view.Targets().size() < mTargetsWhenFilled && mRunner && mRunner->NextLeaves() && more.mKey != 0 && !LeavesTheLevel(view, mExit) && !SomebodyHasHim(view) &&
           std::none_of(mParked.begin(), mParked.end(), [&more](const Parked& parked) { return parked.mGoal.mFact == more; });
}

// The way out on the beast was given up, and on foot he has got to the other one: what barred the first may be gone by now, and out there he is without it for good
bool Owner::LeavesTheBeast(const WorldView& view) const
{
    return mExitGoal && !mRidesOnceMore && mRunner && mRunner->NextLeaves() && RidesInstead(view, mExit, mWaysOut);
}

void Owner::SetOnlyRiddenBeyond(std::vector<s32> exits)
{
    mOnlyRiddenBeyond = std::move(exits);
    for (const s32 exit : mOnlyRiddenBeyond)
    {
        mPort.Log("[core] the next path: only who rides can cross it from Exit " + std::to_string(exit) + ", and it gives no beast");
    }
}

bool Owner::LeadsNowhereOnFoot(const WorldView& view, s32 exit) const
{
    return view.TheBeast().mLives && !IsRidden(view, exit) && std::find(mOnlyRiddenBeyond.begin(), mOnlyRiddenBeyond.end(), exit) != mOnlyRiddenBeyond.end() &&
           std::any_of(mWaysOut.begin(), mWaysOut.end(), [&view](s32 other) { return IsRidden(view, other); });
}

void Owner::PutOffTheWayOut(const WorldView& view)
{
    if (LeadsNowhereOnFoot(view, mExit))
    {
        mPort.Log("[core] the beast lives and the next path can not be crossed without it: Exit " + std::to_string(mExit) + " on foot is no way out, the ridden ones are asked");
        mExits = mWaysOut;
        NextExit(view);
        return;
    }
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
        mPort.Log("[core] the way out is open and he has little or nothing to throw: first what this path gives | carries " + std::to_string(view.Carried()));
        mTargetsWhenFilled = view.Targets().size();
        mExits.insert(mExits.begin(), mExit);
        mExitGoal = false;
        mCurrent = Goal{MoreToThrow(view)};
        Begin(view, mCurrent->mFact, mFind, true);
        // (with something on him already it is only a wish. With nothing it is worth a way round: what comes next may want a throw)
        view.IsTrue(Thrown(Throwing::eCarries)) ? mRunner->SetOnlyAWish() : void();
    }
}

} // namespace BotCore
