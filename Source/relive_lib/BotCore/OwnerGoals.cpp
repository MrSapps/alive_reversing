#include "Owner.hpp"
#include "Explain.hpp"
#include <algorithm>

// The Owner's goals one at a time: each open Mudokon has its own plan (a search of a few states, so nine of them cost nothing); the cheapest that has
// a plan is kept until it is done or proven impossible from here. A goal that ends stuck (a fault, the budget, no plan) is parked with its reason, the next
// is taken; a parked goal is tried again once after another goal was reached. A death or a Mudokon killed ends the run, as before.
namespace BotCore {

static const std::size_t kReasonShown = 240; // search: the reason of a parked goal is cut to this in the report

std::vector<u32> Owner::OpenMudokons(const View& view) const
{
    std::vector<u32> open;
    for (const Mudokon& mud : view.Mudokons())
    {
        if (mud.mAlive && !mud.mRescuedNow && !view.IsTrue(Rescued(mud.mId)))
        {
            open.push_back(mud.mId);
        }
    }
    return open;
}

// A goal never parked, or parked before another goal was reached since
// What the world is now, apart from where Abe stands: a Slig's calm, a switch, who listens or follows, who is dead or rescued
Facts Owner::WorldOf(const View& view)
{
    Facts world;
    for (const Fact& fact : view.Now().Facts())
    {
        if (KindOf(fact) != FactKind::eAt && KindOf(fact) != FactKind::eIn)
        {
            world.push_back(fact);
        }
    }
    return world;
}

// A goal not parked, or parked in another world than this: the facts it was parked on are other than they were (no timer)
bool Owner::Eligible(u32 mud, const View& view) const
{
    const Facts world = WorldOf(view);
    return std::none_of(mParked.begin(), mParked.end(), [&world, mud](const Parked& p) { return p.mMud == mud && p.mWorld == world; });
}

void Owner::Park(u32 mud, const std::string& reason, const View& view)
{
    const std::string& shown = reason;
    mParked.erase(std::remove_if(mParked.begin(), mParked.end(), [mud](const Parked& p) { return p.mMud == mud; }), mParked.end());
    mParked.push_back({mud, shown, mCurrent == mud && mRunner && mRunner->CalmBroke(), WorldOf(view)});
    mPort.Log("[core] goal Rescued(" + std::to_string(mud) + ") parked: " + shown);
}

// The cheapest goal that has a plan from here: false when none has (each is parked with the search's own words)
bool Owner::ChooseGoal(const View& view)
{
    Offers probe;
    mFind(view, probe);
    mCurrent = 0;
    s32 best = -1;
    for (const u32 mud : OpenMudokons(view))
    {
        if (!Eligible(mud, view))
        {
            continue;
        }
        const Bot::Goap::Plan plan = Plan().Make(view, {Rescued(mud)}, probe, {});
        if (!plan.mFound)
        {
            Park(mud, "no plan: " + plan.mMiss + ExplainNeeds(view, probe, {Rescued(mud)}, {}), view);
        }
        else if (best < 0 || plan.mCost < best)
        {
            best = plan.mCost;
            mCurrent = mud;
        }
    }
    if (mCurrent == 0)
    {
        return false;
    }
    mPort.Log("[core] goal Rescued(" + std::to_string(mCurrent) + ") taken, cost " + std::to_string(best));
    std::unique_ptr<Runner> last = std::move(mRunner);
    mRunner = std::make_unique<Runner>(mPort, mOffers, mFind);
    mRunner->Begin(view, {Rescued(mCurrent)});
    mRunner->SetHurry(mHurried.count(mCurrent) != 0);
    mRunner->SetPause([this](const View& v) { return PauseForWorth(v); });
    if (last)
    {
        mRunner->TakeLearnedFrom(*last);
    }
    return true;
}

// Nothing is left but what was parked: what a Slig that noticed him was in the way of comes back once, to be done in a hurry (a sniper sees whoever
// comes in: a person runs). False when there is none
bool Owner::HurryWithTheParked()
{
    const std::size_t before = mParked.size();
    mParked.erase(std::remove_if(mParked.begin(), mParked.end(), [this](const Parked& p) { return p.mCalmBroke && mHurried.insert(p.mMud).second; }), mParked.end());
    if (mParked.size() == before)
    {
        return false;
    }
    mPort.Log("[core] only parked goals are left: " + std::to_string(before - mParked.size()) + " again in a hurry (a Slig may notice him)");
    return true;
}

// The goal after the last one: a Mudokon, or the exit when everyone is rescued. False when only parked goals are left
bool Owner::NextGoal(const View& view)
{
    if (!OpenMudokons(view).empty() || !mParked.empty() || mExit < 0)
    {
        return ChooseGoal(view) || (HurryWithTheParked() && ChooseGoal(view));
    }
    mExitGoal = true;
    mRunner = std::make_unique<Runner>(mPort, mOffers, mFind);
    mRunner->Begin(view, {Left(mExit)});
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
        mParked.erase(std::remove_if(mParked.begin(), mParked.end(), [&view](const Parked& p) { return view.IsTrue(Rescued(p.mMud)); }), mParked.end());
        if (mCurrent == 0 && !mExitGoal && !mSubGoal && !NextGoal(view))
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
            mParked.erase(std::remove_if(mParked.begin(), mParked.end(), [this](const Parked& p) { return p.mMud == mCurrent; }), mParked.end());
            mCurrent = 0;
            continue;
        }
        if (turn == Turn::eStuck && view.KilledCount() <= mKilledAtStart && !mExitGoal)
        {
            Park(mCurrent, mRunner->WhyShort().substr(0, kReasonShown), view);
            mCurrent = 0;
            continue;
        }
        return turn;
    }
    return Turn::eAsking;
}

} // namespace BotCore
