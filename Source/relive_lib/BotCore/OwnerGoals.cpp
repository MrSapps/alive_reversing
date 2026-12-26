#include "Owner.hpp"
#include "Explain.hpp"
#include <algorithm>
#include <iterator>

// The Owner's goals one at a time: each open Mudokon has its own plan (a search of a few states, so nine of them cost nothing); the cheapest that has
// a plan is kept until it is done or proven impossible from here. A goal that ends stuck (a fault, the budget, no plan) is parked with its reason, the next
// is taken; a parked goal is tried again once after another goal was reached. A death or a Mudokon killed ends the run, as before.
namespace BotCore {

static const std::size_t kReasonShown = 240; // search: the reason of a parked goal is cut to this in the report

Facts Owner::OpenMudokons(const View& view)
{
    Facts open;
    for (const Mudokon& mud : view.Mudokons())
    {
        if (mud.mAlive && !mud.mRescuedNow && !view.IsTrue(Rescued(mud.mId)))
        {
            open.push_back(Rescued(mud.mId));
        }
    }
    return open;
}

// Those he goes for: none when only the way out is wanted (the any profile)
Facts Owner::Wanted(const View& view) const
{
    return mSaves ? OpenMudokons(view) : Facts();
}

void Owner::SetOrder(const std::vector<Order::Wish>& order)
{
    std::vector<Order::Wish> goals;
    for (const Order::Wish& wish : order)
    {
        if (wish.mToLeave)
        {
            mToLeaveWith.push_back(wish.mGoal);
        }
        else
        {
            goals.push_back(wish);
        }
    }
    mScript.Set(goals);
}

void Owner::GoOut(const View& view, bool learned)
{
    Begin(view, Left(mExit), mToLeaveWith.empty() ? mFind : [find = mFind, with = mToLeaveWith](const View& v, Offers& offers) {
        find(v, offers);
        offers.SetToLeaveWith(with);
    }, learned);
}

// What is offered for a goal: with a way the script asks for, nothing of the other ways
Runner::Finder Owner::FindFor(const Goal& goal) const
{
    if (goal.mHow == How::eAny)
    {
        return mFind;
    }
    return [find = mFind, way = goal.mHow](const View& view, Offers& offers) {
        find(view, offers);
        offers.KeepOnly(way);
    };
}

// A Runner for the next goal; what the last one spent is kept, and what it learned if this is the same world
void Owner::Begin(const View& view, const Fact& goal, const Runner::Finder& find, bool learned)
{
    const std::unique_ptr<Runner> last = std::move(mRunner);
    mRunner = std::make_unique<Runner>(mPort, mOffers, find);
    mRunner->SetMindsMudokons(mSaves);
    mRunner->SetSpared(mScript.StillToTake(view));
    mRunner->Begin(view, {goal});
    mRunner->SetPause([this](const View& v) { return PauseForWorth(v) || NearerNow(v); });
    mRunner->SetAfterwards([this](const View& there) {
        std::vector<Runner::Wanted> after;
        for (const Goal& next : mScript.Open(there, Wanted(there)))
        {
            if (!there.IsTrue(next.mFact) && !(mCurrent && next == *mCurrent))
            {
                after.push_back({next.mFact, FindFor(next)});
            }
        }
        for (const s32 exit : mExits)
        {
            if (mCurrent)
            {
                after.push_back({Left(exit), mFind}); // (nothing else is wanted: a way out, and the first may have none once the goal is made)
            }
        }
        return after;
    });
    if (last)
    {
        mSpent.Add(last->Count());
        mRunner->TakeLearnedFrom(*last, learned);
    }
    mRunner->Owe(mOwed);
}

// The first goal of the script that has a plan from here, else the cheapest of the others: false when none has (each is parked with the search's own words)
bool Owner::ChooseGoal(const View& view)
{
    mCurrent.reset();
    std::pair<u32, s32> best; // its line (none: after all of them), the plan's cost
    for (const Goal& goal : mScript.Open(view, Wanted(view)))
    {
        const u32 place = static_cast<u32>(goal.mLine); // (-1 is the last of all)
        if (!Eligible(goal, view) || (mCurrent && place > best.first))
        {
            continue;
        }
        Offers probe;
        FindFor(goal)(view, probe);
        const Bot::Goap::Plan plan = Plan().Make(view, {goal.mFact}, probe, {});
        if (!plan.mFound)
        {
            Park(goal, "no plan: " + plan.mMiss + ExplainNeeds(view, probe, {goal.mFact}, {}), view);
        }
        else if (!mCurrent || std::make_pair(place, plan.mCost) < best)
        {
            best = {place, plan.mCost};
            mCurrent = goal;
        }
    }
    if (!mCurrent)
    {
        return false;
    }
    mPort.Log("[core] goal " + FactText(mCurrent->mFact) + " taken, cost " + std::to_string(best.second));
    Begin(view, mCurrent->mFact, FindFor(*mCurrent), true);
    return true;
}

// The way out, the next of them that has not failed. False when there is none left
bool Owner::NextExit(const View& view)
{
    if (mExits.empty())
    {
        return false;
    }
    if (!mParked.empty())
    {
        mPort.Log("[core] on to the next path: " + std::to_string(mParked.size()) + " goals stay parked, " + std::to_string(Wanted(view).size()) + " Mudokons stay behind");
    }
    mExitGoal = true;
    mExit = mExits.front();
    GoOut(view, false);
    mExits.erase(mExits.begin());
    return true;
}

// The goal after the last one: a Mudokon, or the exit when everyone is rescued or only parked goals are left. False when there is no way out either
bool Owner::NextGoal(const View& view)
{
    if (Wanted(view).empty())
    {
        Unpark([](const Goal& goal) { return KindOf(goal.mFact) != FactKind::eRescued; }); // (what was only to help them)
    }
    const bool open = !mScript.Open(view, Wanted(view)).empty() || !mParked.empty();
    return (open && ChooseGoal(view)) || NextExit(view);
}

// The goal in hand can not be reached: it is parked, or it was a way out and the next one is tried. False when there is none
bool Owner::GoOnFromStuck(const View& view)
{
    StoppedBy(view);
    const std::string why = mRunner->WhyShort().substr(0, kReasonShown);
    if (!mExitGoal)
    {
        Park(*mCurrent, why, view);
        mCurrent.reset();
        return true;
    }
    if (mExits.empty() && !mToLeaveWith.empty())
    {
        mPort.Log("[core] no way out with " + FactText(mToLeaveWith.front()) + ": he goes without");
        mToLeaveWith.clear();
        mExits = mAllExits;
    }
    if (!NextExit(view))
    {
        return StandElsewhere(view);
    }
    mPort.Log("[core] that way out failed, the next one is tried: " + why);
    return true;
}

// A goal of a held Slig is reached or can not be: the next of the list, while it is still held. False when it goes on
bool Owner::AfterTheSubGoal(const View& view, Turn turn)
{
    const bool failed = turn == Turn::eStuck && (!mSaves || view.KilledCount() <= mKilledAtStart);
    if (turn != Turn::eDone && !failed)
    {
        return false;
    }
    if (failed)
    {
        mWorthFailed.push_back({mSubFact, WorldOf(view)});
        mPort.Log("[core] worth: " + FactText(mSubFact) + " with Slig#" + std::to_string(mHeld) + ": " + mRunner->WhyShort().substr(0, kReasonShown));
    }
    mSubGoal = false;
    TakeWorth(view);
    return true;
}

Turn Owner::StepGoals(const View& view)
{
    const s32 open = static_cast<s32>(Wanted(view).size());
    const bool own = mCurrent && KindOf(mCurrent->mFact) == FactKind::eRescued && view.IsTrue(mCurrent->mFact);
    mByItself += std::max(0, mOpen - open - (own && mOpen != open ? 1 : 0));
    mOpen = open;
    for (int tries = 0; tries < 2; tries++)
    {
        LookAtHeld(view);
        // (one that was given up may have gone through a portal opened for another: it is off the list)
        Unpark([&view](const Goal& goal) { return view.IsTrue(goal.mFact); });
        mScript.CrossOff(view, mCurrent ? &*mCurrent : nullptr, [this, &view](const Goal& goal) { return Eligible(goal, view); });
        if (mExitGoal && mRunner && mRunner->AtBoundary() && NearerNow(view))
        {
            TurnBackFor(*NearerNow(view));
        }
        if (mExitGoal && mLookedAside && !mSubGoal)
        {
            GoOut(view, true); // (what the Slig he held was worth is done: on to the way out)
            mLookedAside = false;
        }
        if (!mCurrent && !mExitGoal && !mSubGoal && !NextGoal(view))
        {
            return Turn::eDone; // only parked goals are left (the report lists them)
        }
        NoteWhereHeStands(view);
        const Turn turn = mRunner->Step(view);
        NoteWorth(view);
        if (mElsewhere && (turn == Turn::eDone || turn == Turn::eStuck))
        {
            mElsewhere = false;
            GoOut(view, false); // (from wherever he is now: a way back that failed half way is another place too)
            continue;
        }
        if (turn == Turn::eDone && mExitGoal && !mSubGoal)
        {
            return Turn::eDone;
        }
        if (mSubGoal && AfterTheSubGoal(view, turn))
        {
            continue;
        }
        if (turn == Turn::eDone)
        {
            mStoppedBy.clear();
            mTimesParked.clear();
            Unpark([this](const Goal& goal) { return goal == *mCurrent; });
            mScript.Reached(*mCurrent);
            mCurrent.reset();
            continue;
        }
        if (turn == Turn::eStuck && (!mSaves || view.KilledCount() <= mKilledAtStart) && GoOnFromStuck(view))
        {
            continue;
        }
        return turn;
    }
    return Turn::eAsking;
}

} // namespace BotCore
