#include "Owner.hpp"
#include "../World/LeadsOn.hpp"
#include <algorithm>

namespace BotCore {

void Owner::Enter(const WorldView& view, s32 destLevel, s32 destPath, bool savesMudokons, u32 onlyMud, const ExitOrder& order)
{
    mRunner = std::make_unique<Runner>(mPort, mOffers, mFind);
    mRunner->SetRounds(&mRounds);
    mSaves = savesMudokons;
    mCameOnFoot = !view.IsTrue(InWell());
    if (onlyMud == 0)
    {
        mOneAtATime = true;
        mWaysOut = LeadsOn::ExitsTo(view.Map(), destLevel, destPath);
        mExits = mWaysOut = order ? order(mWaysOut) : mWaysOut;
        mTotal = static_cast<s32>(Wanted(view).size());
        mOpen = mTotal;
        mKilledAtStart = view.KilledCount();
        return;
    }
    mRunner->Begin(view, {Rescued(onlyMud)});
}

Turn Owner::Step(const WorldView& view)
{
    // (while he walks in, falls, climbs or gets on the beast he stands in no cell of the map: nothing can be planned from there, and nothing is given up for it)
    if (!view.Map().Nodes().empty() && view.CellOf(Who::Abe()) < 0 && mRunner->AtBoundary())
    {
        return Turn::eAsking;
    }
    if (!mAskedHowHeCame && view.CellOf(Who::Abe()) >= 0)
    {
        mAskedHowHeCame = true;
        mCameInBy = mCameOnFoot ? CameInBy(view, mWaysOut) : -1;
    }
    return mOneAtATime ? StepGoals(view) : mRunner->Step(view);
}

std::string Owner::Report(s32 rescued, s32 killed) const
{
    Counts spent = mSpent;
    if (mRunner)
    {
        spent.Add(mRunner->Count());
    }
    std::string out = "rescued " + std::to_string(rescued) + " killed " + std::to_string(killed);
    if (mOneAtATime)
    {
        out += " goals " + std::to_string(mTotal - mOpen) + " of " + std::to_string(mTotal) + (mByItself > 0 ? " (" + std::to_string(mByItself) + " with another's chant)" : "") + " | " + mScript.Report() + " | put off " + std::to_string(mPutOff);
    }
    out += " | " + spent.Text();
    for (const Parked& p : mParked)
    {
        out += (&p == &mParked.front() ? " | given up: " : "; ") + FactText(p.mGoal.mFact) + ": " + p.mReason;
    }
    return out;
}

} // namespace BotCore
