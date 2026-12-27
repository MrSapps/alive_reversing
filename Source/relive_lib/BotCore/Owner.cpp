#include "Owner.hpp"
#include <algorithm>

namespace BotCore {

// The exits of the map that lead to that path (level -1: of the same level, or the only one of that number) (the same way out on two floors is two of them)
static std::vector<s32> ExitsTo(const Bot::NavGraph& map, s32 level, s32 path)
{
    std::vector<s32> exits;
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(map.Exits()[i].mFeature)];
        if ((way.mDestPath == path && (level < 0 || way.mDestLevel == level)) || (way.mOnDestPath == path && (level < 0 || way.mOnDestLevel == level)))
        {
            exits.push_back(static_cast<s32>(i));
        }
    }
    return exits;
}

void Owner::Enter(const View& view, s32 destLevel, s32 destPath, bool savesMudokons, u32 onlyMud)
{
    mRunner = std::make_unique<Runner>(mPort, mOffers, mFind);
    mRunner->SetRounds(&mRounds);
    mSaves = savesMudokons;
    mCameOnFoot = !view.IsTrue(InWell());
    if (onlyMud == 0)
    {
        mOneAtATime = true;
        mExits = mWaysOut = ExitsTo(view.Map(), destLevel, destPath);
        mTotal = static_cast<s32>(Wanted(view).size());
        mOpen = mTotal;
        mKilledAtStart = view.KilledCount();
        return;
    }
    mRunner->Begin(view, {Rescued(onlyMud)});
}

Turn Owner::Step(const View& view)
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
