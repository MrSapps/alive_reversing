#include "Owner.hpp"
#include <algorithm>

namespace BotCore {

bool Owner::Takes(const Bot::Profile& profile, const std::string& levelName, s32 path, s32& destPath, u32& onlyMud)
{
    const std::string here = levelName + "/" + std::to_string(path);
    for (const std::string& entry : profile.mCoreIn)
    {
        const std::size_t plus = entry.find('+');
        const std::string named = entry.substr(0, plus);
        const std::size_t arrow = named.find('>');
        if (named.substr(0, arrow) == here)
        {
            destPath = arrow == std::string::npos ? -1 : std::stoi(named.substr(arrow + 1));
            onlyMud = plus == std::string::npos ? 0 : static_cast<u32>(std::stoul(entry.substr(plus + 1)));
            return true;
        }
    }
    return false;
}

// The exits of the map that lead to destPath (the same way out on two floors is two of them)
static std::vector<s32> ExitsTo(const Bot::NavGraph& map, s32 destPath)
{
    std::vector<s32> exits;
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        if (map.Input().mFeatures[static_cast<std::size_t>(map.Exits()[i].mFeature)].mDestPath == destPath)
        {
            exits.push_back(static_cast<s32>(i));
        }
    }
    return exits;
}

void Owner::Enter(const View& view, s32 destPath, bool savesMudokons, u32 onlyMud)
{
    mRunner = std::make_unique<Runner>(mPort, mOffers, mFind);
    if (onlyMud == 0 && savesMudokons)
    {
        mOneAtATime = true;
        mExits = ExitsTo(view.Map(), destPath);
        mTotal = static_cast<s32>(OpenMudokons(view).size());
        mOpen = mTotal;
        mKilledAtStart = view.KilledCount();
        return;
    }
    const std::vector<s32> exits = ExitsTo(view.Map(), destPath);
    mRunner->Begin(view, onlyMud != 0 ? Facts{Rescued(onlyMud)} : Plan::GoalsOf(view, exits.empty() ? -1 : exits[0], savesMudokons));
}

Turn Owner::Step(const View& view)
{
    // (while he walks in, falls, climbs or gets on the beast he stands in no cell of the map: nothing can be planned from there, and nothing is given up for it)
    if (!view.Map().Nodes().empty() && view.CellOf(Who::Abe()) < 0 && mRunner->AtBoundary())
    {
        return Turn::eAsking;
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
