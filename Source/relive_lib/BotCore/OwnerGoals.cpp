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
bool Owner::Eligible(u32 mud) const
{
    return std::none_of(mParked.begin(), mParked.end(), [this, mud](const Parked& p) { return p.mMud == mud && p.mEpoch >= mReached; });
}

void Owner::Park(u32 mud, const std::string& reason)
{
    const std::string& shown = reason;
    mParked.erase(std::remove_if(mParked.begin(), mParked.end(), [mud](const Parked& p) { return p.mMud == mud; }), mParked.end());
    mParked.push_back({mud, shown, mReached});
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
        if (!Eligible(mud))
        {
            continue;
        }
        const Bot::Goap::Plan plan = Plan().Make(view, {Rescued(mud)}, probe, {});
        if (!plan.mFound)
        {
            Park(mud, "no plan: " + plan.mMiss + ExplainNeeds(view, probe, {Rescued(mud)}, {}));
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
    if (last)
    {
        mRunner->TakeLearnedFrom(*last);
    }
    return true;
}

Turn Owner::StepGoals(const View& view)
{
    for (int tries = 0; tries < 2; tries++)
    {
        if (mCurrent == 0 && !mExitGoal)
        {
            if (OpenMudokons(view).empty() && mParked.empty() && mExit >= 0)
            {
                // everyone is rescued: the exit is the last goal
                mExitGoal = true;
                mRunner = std::make_unique<Runner>(mPort, mOffers, mFind);
                mRunner->Begin(view, {Left(mExit)});
            }
            else if (!ChooseGoal(view))
            {
                return Turn::eDone; // only parked goals are left (the report lists them)
            }
        }
        const Turn turn = mRunner->Step(view);
        if (turn == Turn::eDone && mExitGoal)
        {
            return Turn::eDone;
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
            Park(mCurrent, mRunner->WhyShort().substr(0, kReasonShown));
            mCurrent = 0;
            continue;
        }
        return turn;
    }
    return Turn::eAsking;
}

} // namespace BotCore
