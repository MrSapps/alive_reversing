#include "Owner.hpp"
#include "Explain.hpp"
#include <algorithm>
#include <tuple>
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
    mScript.Set(order);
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
    mRunner->SetRounds(&mRounds);
    mRunner->SetMindsMudokons(mSaves);
    mRunner->SetSpared(mScript.StillToTake(view));
    mRunner->Begin(view, {goal});
    mRunner->SetPause([this](const View& v) { return PauseForWorth(v) || NearerNow(v) || LeavesTheBeast(v) || FillsUpFirst(v) || WantsToLookBack(v); });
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
    // its line, after those the Mudokons no line names, after them what a hub's door wants; then how far off it is, and of two as far off the one with the cheaper plan
    const auto placeOf = [](const Goal& goal) { return goal.mAfterPeople ? std::make_pair(2, goal.mLine) : goal.mLine >= 0 ? std::make_pair(0, goal.mLine) : std::make_pair(1, 0); };
    std::tuple<std::pair<s32, s32>, s32, s32> best;
    for (const Goal& goal : mScript.Open(view, Wanted(view)))
    {
        const std::pair<s32, s32> place = placeOf(goal);
        if (!Eligible(goal, view) || (mCurrent && place > std::get<0>(best)))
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
        else if (const std::tuple<std::pair<s32, s32>, s32, s32> cost = {place, FarOff(view, goal), plan.mCost}; !mCurrent || cost < best)
        {
            best = cost;
            mCurrent = goal;
        }
    }
    if (!mCurrent)
    {
        return false;
    }
    mPort.Log("[core] goal " + FactText(mCurrent->mFact) + " taken, cost " + std::to_string(std::get<2>(best)) + ", " + std::to_string(std::get<1>(best)) + " off");
    Begin(view, mCurrent->mFact, FindFor(*mCurrent), true);
    return true;
}

bool Owner::IsRidden(const View& view, s32 exit)
{
    const Cell at = view.Map().Exits()[static_cast<std::size_t>(exit)].mNode;
    return at >= 0 && view.Map().Nodes()[static_cast<std::size_t>(at)].mRide;
}

bool Owner::RidesInstead(const View& view, s32 exit, const std::vector<s32>& left)
{
    return !IsRidden(view, exit) && view.IsTrue(BeastCame()) && std::any_of(left.begin(), left.end(), [&view](s32 other) { return IsRidden(view, other); });
}

// Which of the ways out comes first: while the beast he rides lives in this path, one that he takes on it. Left behind it is gone, and what the next path has for
// it he can not know. (The same way on foot is another of them: it is tried when he can not get out on the beast.) Else one that is not the way he walked in by:
// through that one he is back where he was with nothing done, and the other may come out elsewhere in the same path (a well that a lever turns there)
std::size_t Owner::FirstOf(const View& view, const std::vector<s32>& exits, s32 cameInBy)
{
    const std::vector<Bot::NavExit>& ways = view.Map().Exits();
    const auto ridden = [&view](s32 exit) { return IsRidden(view, exit); };
    auto first = view.IsTrue(BeastCame()) ? std::find_if(exits.begin(), exits.end(), ridden) : exits.end();
    if (first == exits.end() && cameInBy >= 0)
    {
        // (the same way out for who rides is the same feature: it is no other way)
        first = std::find_if(exits.begin(), exits.end(), [&](s32 exit) { return ways[static_cast<std::size_t>(exit)].mFeature != ways[static_cast<std::size_t>(cameInBy)].mFeature; });
    }
    return first == exits.end() ? 0 : static_cast<std::size_t>(first - exits.begin());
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
    const std::size_t first = FirstOf(view, mExits, mCameInBy);
    mExit = mExits[first];
    Begin(view, Left(mExit), mFind, false);
    mExits.erase(mExits.begin() + static_cast<std::ptrdiff_t>(first));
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
    return (open && ChooseGoal(view)) || ArmsHimself(view) || NextExit(view);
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

// From wherever he is now: a way back that failed half way is another place too, and may have done what a way out wanted. Those left behind first: what was in the way
// to them comes and goes (a ball, a Slig on its beat). Not where he has not got away from the place they were given up in
void Owner::TryEverythingAgain(const View& view, bool elsewhere)
{
    mElsewhere = false;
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

// He stands at the way out and somebody is left behind: he goes for them once more before he leaves. What was in the way to them when they were given up is elsewhere by
// now, and once he is out there is no way back. Once, until another one is saved
bool Owner::WantsToLookBack(const View& view) const
{
    return mExitGoal && !mSubGoal && !mLookedBack && mOpen > 0 && view.IsTrue(In(Who::Abe(), {PlaceKind::eExit, static_cast<u32>(mExit)}));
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
        if (mExitGoal && mRunner && mRunner->AtBoundary())
        {
            PutOffTheWayOut(view);
        }
        if (mExitGoal && mLookedAside && !mSubGoal)
        {
            // (what the Slig he held was worth is done: on to the way out, or to those left behind that it stood before)
            mOpen > 0 ? TryEverythingAgain(view, true) : Begin(view, Left(mExit), mFind, true);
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
            TryEverythingAgain(view, view.CellOf(Who::Abe()) != mGivenUpIn);
            continue;
        }
        const bool left = turn == Turn::eDone && mExitGoal && !mSubGoal;
        if (!left && mSubGoal && AfterTheSubGoal(view, turn))
        {
            continue;
        }
        if (turn == Turn::eDone && !left)
        {
            mStoppedBy.clear();
            mLookedBack = false;
            KindOf(mCurrent->mFact) == FactKind::eRescued ? mTakenToArm.clear() : void();
            mTimesParked.clear();
            Unpark([this](const Goal& goal) { return goal == *mCurrent; });
            mScript.Reached(*mCurrent);
            mCurrent.reset();
            mCheckWorth = mHeld != 0;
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
