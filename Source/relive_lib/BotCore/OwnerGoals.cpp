#include "Owner.hpp"
#include "Explain.hpp"
#include <algorithm>
#include <iterator>

// The Owner's goals one at a time: each open Mudokon has its own plan (a search of a few states, so nine of them cost nothing); the cheapest that has
// a plan is kept until it is done or proven impossible from here. A goal that ends stuck (a fault, the budget, no plan) is parked with its reason, the next
// is taken; a parked goal is tried again once after another goal was reached. A death or a Mudokon killed ends the run, as before.
namespace BotCore {

static const s32 kParkedAgain = 3; // search: a goal put off that often since the last one that was reached waits for the next that is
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

// What the world is now, apart from where Abe stands: a Slig's calm, a switch, who listens or follows, who is dead or rescued
Facts Owner::WorldOf(const View& view)
{
    Facts world;
    for (const Fact& fact : view.Now().Facts())
    {
        if (KindOf(fact) != FactKind::eAt && KindOf(fact) != FactKind::eIn && KindOf(fact) != FactKind::eThrough)
        {
            world.push_back(fact);
        }
    }
    return world;
}

// A goal not parked, or parked in another world than this: the facts it was parked on are other than they were (no timer)
bool Owner::Eligible(const Goal& goal, const View& view) const
{
    const auto times = mTimesParked.find(goal);
    if (times != mTimesParked.end() && times->second >= kParkedAgain)
    {
        return false;
    }
    const Facts world = WorldOf(view);
    return std::none_of(mParked.begin(), mParked.end(), [&](const Parked& p) { return p.mGoal == goal && p.mWorld == world; });
}

void Owner::Unpark(const std::function<bool(const Goal&)>& done)
{
    mParked.erase(std::remove_if(mParked.begin(), mParked.end(), [&done](const Parked& p) { return done(p.mGoal); }), mParked.end());
}

void Owner::Park(const Goal& goal, const std::string& reason, const View& view)
{
    Unpark([&goal](const Goal& g) { return g == goal; });
    mParked.push_back({goal, reason, WorldOf(view)});
    mTimesParked[goal]++;
    mPutOff++;
    mPort.Log("[core] goal " + FactText(goal.mFact) + " parked: " + reason);
}

// A Runner for the next goal; what the last one spent is kept, and what it learned if this is the same world
void Owner::Begin(const View& view, const Fact& goal, const Runner::Finder& find, bool learned)
{
    const std::unique_ptr<Runner> last = std::move(mRunner);
    mRunner = std::make_unique<Runner>(mPort, mOffers, find);
    mRunner->SetSpared(mScript.StillToTake(view));
    mRunner->Begin(view, {goal});
    mRunner->SetPause([this](const View& v) { return PauseForWorth(v); });
    mRunner->SetAfterwards([this](const View& there) {
        std::vector<Runner::Wanted> after;
        for (const Goal& next : mScript.Open(there, OpenMudokons(there)))
        {
            if (!there.IsTrue(next.mFact) && !(mCurrent && next == *mCurrent))
            {
                after.push_back({next.mFact, FindFor(next)});
            }
        }
        if (mCurrent && !mExits.empty())
        {
            after.push_back({Left(mExits.front()), mFind}); // (nothing else is wanted: the way out)
        }
        return after;
    });
    if (last)
    {
        mSpent.Add(last->Count());
    }
    if (last && learned)
    {
        mRunner->TakeLearnedFrom(*last);
    }
}

// The first goal of the script that has a plan from here, else the cheapest of the others: false when none has (each is parked with the search's own words)
bool Owner::ChooseGoal(const View& view)
{
    mCurrent.reset();
    std::pair<u32, s32> best; // its line (none: after all of them), the plan's cost
    for (const Goal& goal : mScript.Open(view, OpenMudokons(view)))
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
        mPort.Log("[core] on to the next path: " + std::to_string(mParked.size()) + " goals stay parked, " + std::to_string(OpenMudokons(view).size()) + " Mudokons stay behind");
    }
    mExitGoal = true;
    Begin(view, Left(mExits.front()), mFind, false);
    mExits.erase(mExits.begin());
    return true;
}

// The goal after the last one: a Mudokon, or the exit when everyone is rescued or only parked goals are left. False when there is no way out either
bool Owner::NextGoal(const View& view)
{
    if (OpenMudokons(view).empty())
    {
        Unpark([](const Goal& goal) { return KindOf(goal.mFact) != FactKind::eRescued; }); // (what was only to help them)
    }
    const bool open = !mScript.Open(view, OpenMudokons(view)).empty() || !mParked.empty();
    return (open && ChooseGoal(view)) || NextExit(view);
}

// The goal in hand can not be reached: it is parked, or it was a way out and the next one is tried. False when there is none
bool Owner::GoOnFromStuck(const View& view)
{
    const std::string why = mRunner->WhyShort().substr(0, kReasonShown);
    if (!mExitGoal)
    {
        Park(*mCurrent, why, view);
        mCurrent.reset();
        return true;
    }
    if (!NextExit(view))
    {
        return false;
    }
    mPort.Log("[core] that way out failed, the next one is tried: " + why);
    return true;
}

Turn Owner::StepGoals(const View& view)
{
    // (while he walks in, falls or climbs he stands in no cell of the map: nothing can be planned from there, and nothing is given up for it)
    if (!view.Map().Nodes().empty() && view.CellOf(Who::Abe()) < 0 && mRunner->AtBoundary())
    {
        return Turn::eAsking;
    }
    const s32 open = static_cast<s32>(OpenMudokons(view).size());
    const bool own = mCurrent && KindOf(mCurrent->mFact) == FactKind::eRescued && view.IsTrue(mCurrent->mFact);
    mByItself += std::max(0, mOpen - open - (own && mOpen != open ? 1 : 0));
    mOpen = open;
    for (int tries = 0; tries < 2; tries++)
    {
        LookAtHeld(view);
        // (one that was given up may have gone through a portal opened for another: it is off the list)
        Unpark([&view](const Goal& goal) { return view.IsTrue(goal.mFact); });
        mScript.CrossOff(view, mCurrent ? &*mCurrent : nullptr, [this, &view](const Goal& goal) { return Eligible(goal, view); });
        if (!mCurrent && !mExitGoal && !mSubGoal && !NextGoal(view))
        {
            return Turn::eDone; // only parked goals are left (the report lists them)
        }
        const Turn turn = mRunner->Step(view);
        NoteWorth(view);
        if (turn == Turn::eDone && mExitGoal)
        {
            return Turn::eDone;
        }
        if (turn == Turn::eDone && mSubGoal)
        {
            mSubGoal = false;
            TakeWorth(view); // (if the Slig is still held, the next of the list: the goal is done, nothing is in flight)
            continue;
        }
        if (turn == Turn::eStuck && mSubGoal && view.KilledCount() <= mKilledAtStart)
        {
            mWorthFailed.push_back({mSubFact, WorldOf(view)});
            mPort.Log("[core] worth: " + FactText(mSubFact) + " with Slig#" + std::to_string(mHeld) + ": " + mRunner->WhyShort().substr(0, kReasonShown));
            mSubGoal = false;
            TakeWorth(view); // (the next of the list, while it is still held)
            continue;
        }
        if (turn == Turn::eDone)
        {
            mReached++;
            mTimesParked.clear();
            Unpark([this](const Goal& goal) { return goal == *mCurrent; });
            mScript.Reached(*mCurrent);
            mCurrent.reset();
            continue;
        }
        if (turn == Turn::eStuck && view.KilledCount() <= mKilledAtStart && GoOnFromStuck(view))
        {
            continue;
        }
        return turn;
    }
    return Turn::eAsking;
}

} // namespace BotCore
