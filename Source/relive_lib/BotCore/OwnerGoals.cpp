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
    mOrder.clear();
    mHow.clear();
    for (const Order::Wish& wish : order)
    {
        mOrder.push_back(wish.mGoal);
        mHow[wish.mGoal.mKey] = wish.mHow;
    }
    const auto isRescue = [](const Fact& goal) { return KindOf(goal) == FactKind::eRescued; };
    mWayOut.assign(std::find_if(mOrder.rbegin(), mOrder.rend(), isRescue).base(), mOrder.end());
}

// What is offered for a goal: with a way the order asks for, nothing of the other ways
Runner::Finder Owner::FindFor(const Fact& goal) const
{
    const auto how = mHow.find(goal.mKey);
    if (how == mHow.end() || how->second == How::eAny)
    {
        return mFind;
    }
    return [find = mFind, way = how->second](const View& view, Offers& offers) {
        find(view, offers);
        offers.KeepOnly(way);
    };
}

// A goal of the order that is true when its turn comes is done with: those before it are done or put off (a switch may well have the value now that is only
// wanted later, after something else)
void Owner::CrossOff(const View& view)
{
    for (std::size_t i = 0; i < mOrder.size();)
    {
        if (view.IsTrue(mOrder[i]) && KindOf(mOrder[i]) == FactKind::eThrown)
        {
            i++; // (what he has to throw may be thrown yet: then he fetches another)
        }
        else if (view.IsTrue(mOrder[i]))
        {
            mOrder.erase(mOrder.begin() + static_cast<std::ptrdiff_t>(i));
        }
        else if (Eligible(mOrder[i], view))
        {
            return;
        }
        else
        {
            i++;
        }
    }
}

// The goals to choose from: what the path's order names, in its order, then every other Mudokon. When nobody is left to rescue only what
// stands after the last rescue: that is for the way out
Facts Owner::OpenGoals(const View& view) const
{
    const Facts muds = OpenMudokons(view);
    const auto in = [](const Facts& facts, const Fact& fact) { return std::find(facts.begin(), facts.end(), fact) != facts.end(); };
    Facts open;
    for (const Fact& goal : mOrder)
    {
        if (muds.empty() && !in(mWayOut, goal))
        {
            continue;
        }
        if (KindOf(goal) != FactKind::eRescued ? !view.IsTrue(goal) : in(muds, goal))
        {
            open.push_back(goal);
        }
    }
    std::copy_if(muds.begin(), muds.end(), std::back_inserter(open), [&](const Fact& mud) { return !in(mOrder, mud); });
    return open;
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
bool Owner::Eligible(const Fact& goal, const View& view) const
{
    const auto times = mTimesParked.find(goal.mKey);
    if (times != mTimesParked.end() && times->second >= kParkedAgain)
    {
        return false;
    }
    const Facts world = WorldOf(view);
    return std::none_of(mParked.begin(), mParked.end(), [&](const Parked& p) { return p.mGoal == goal && p.mWorld == world; });
}

void Owner::Unpark(const std::function<bool(const Fact&)>& done)
{
    mParked.erase(std::remove_if(mParked.begin(), mParked.end(), [&done](const Parked& p) { return done(p.mGoal); }), mParked.end());
}

void Owner::Park(const Fact& goal, const std::string& reason, const View& view)
{
    Unpark([&goal](const Fact& f) { return f == goal; });
    mParked.push_back({goal, reason, WorldOf(view)});
    mTimesParked[goal.mKey]++;
    mPort.Log("[core] goal " + FactText(goal) + " parked: " + reason);
}

// The Sligs the order still wants taken over: alive until then
Facts Owner::StillToTake(const View& view) const
{
    Facts alive;
    for (const Fact& goal : mOrder)
    {
        if (KindOf(goal) == FactKind::eHolds && !view.IsTrue(Dead(IdOf(goal))))
        {
            alive.push_back({Dead(IdOf(goal)).mKey, 0});
        }
    }
    return alive;
}

// The first goal of the path's order that has a plan from here, else the cheapest of the others: false when none has (each is parked with the search's own words)
bool Owner::ChooseGoal(const View& view)
{
    mCurrent.reset();
    std::pair<std::ptrdiff_t, s32> best; // its place in the order (past its end: not named), the plan's cost
    for (const Fact& goal : OpenGoals(view))
    {
        const std::ptrdiff_t place = std::find(mOrder.begin(), mOrder.end(), goal) - mOrder.begin();
        if (!Eligible(goal, view) || (mCurrent && place > best.first))
        {
            continue;
        }
        Offers probe;
        FindFor(goal)(view, probe);
        const Bot::Goap::Plan plan = Plan().Make(view, {goal}, probe, {});
        if (!plan.mFound)
        {
            Park(goal, "no plan: " + plan.mMiss + ExplainNeeds(view, probe, {goal}, {}), view);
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
    mPort.Log("[core] goal " + FactText(*mCurrent) + " taken, cost " + std::to_string(best.second));
    std::unique_ptr<Runner> last = std::move(mRunner);
    mRunner = std::make_unique<Runner>(mPort, mOffers, FindFor(*mCurrent));
    mRunner->SetSpared(StillToTake(view));
    mRunner->Begin(view, {*mCurrent});
    mRunner->SetPause([this](const View& v) { return PauseForWorth(v); });
    if (last)
    {
        mRunner->TakeLearnedFrom(*last);
    }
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
    mRunner = std::make_unique<Runner>(mPort, mOffers, mFind);
    mRunner->Begin(view, {Left(mExits.front())});
    mExits.erase(mExits.begin());
    return true;
}

// The goal after the last one: a Mudokon, or the exit when everyone is rescued or only parked goals are left. False when there is no way out either
bool Owner::NextGoal(const View& view)
{
    if (OpenMudokons(view).empty())
    {
        Unpark([](const Fact& goal) { return KindOf(goal) != FactKind::eRescued; }); // (what was only to help them)
    }
    const bool open = !OpenGoals(view).empty() || !mParked.empty();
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
    mOpen = static_cast<s32>(OpenMudokons(view).size());
    for (int tries = 0; tries < 2; tries++)
    {
        LookAtHeld(view);
        // (one that was given up may have gone through a portal opened for another: it is off the list)
        Unpark([&view](const Fact& goal) { return view.IsTrue(goal); });
        CrossOff(view);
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
            Unpark([this](const Fact& goal) { return goal == *mCurrent; });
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
