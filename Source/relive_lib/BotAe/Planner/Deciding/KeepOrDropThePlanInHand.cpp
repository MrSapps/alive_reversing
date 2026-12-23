#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// Keeps the plan in hand (fills best, wantedNow); a Mudokon that was left as it was for something else and is free
// now is weighed again.
std::optional<bool> Bot::KeepThePlanInHandUnlessAMudokonIsFreeNow(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<GoalSpec>& goals = re.mGoals;
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;

    re.mBest = KeptPlan(domain, actions, order.size());
    Goap::Plan& best = re.mBest;
    // (AE, with every Mudokon to save: nor once one that was left as it was for something else then is free of that and
    // can be got at: it is weighed against the plan while he is by it. The Mines' path 1: the two wired Mudokons of the
    // wheels of 110, free once they had turned them, were left there for the plan for #6001 far off, and the door of 66
    // behind which they are was shut for good when its Slig died. The walkthrough: "Have them both Work to operate them,
    // then bring them ahead to the next portal and free them".)
    std::set<u32>& wantedNow = re.mWantedNow;
    mGriefWaited = false;
    for (const auto& entry : mIsAe && SavesMudokons() ? order : NoneOf<std::pair<s32, std::size_t>>())
    {
        const Goap::Fact& fact = goals[entry.second].second[0];
        if (Domain::WantedAsItIs(domain.mStart, fact, actions, false))
        {
            wantedNow.insert(fact.mKey);
        }
        else if (best.mFound && mKeptWanted.count(fact.mKey) != 0 && !HandForExit(domain, fact))
        {
            Log(goals[entry.second].first + " is no longer wanted as it is: the plan for " + mKeptGoalName + " thought out again");
            best = Goap::Plan{};
            // (it first, and the ones that stood by it with it: the wheels of 110 had #32003 in the plan's team and
            // #32002 tagging along, both at the wheels after. Weighed by cost alone the plan for #6001 came first again.)
            mFreed.insert(fact.mKey);
            if (const Entity* freed = mWorld.Find(fact.mKey - Key::Mud(0)))
            {
                const s32 fx = freed->mLive ? freed->mLiveX : freed->CentreX();
                const s32 fy = freed->mLive ? freed->mLiveY : freed->mY2;
                for (const Entity& e : mWorld.mEntities)
                {
                    const s32 ex = e.mLive ? e.mLiveX : e.CentreX();
                    const s32 ey = e.mLive ? e.mLiveY : e.mY2;
                    if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mHalf == freed->mHalf && std::abs(ex - fx) <= 150 && std::abs(ey - fy) <= 30)
                    {
                        mFreed.insert(Key::Mud(e.mId));
                    }
                }
            }
        }
    }
    return std::nullopt;
}

// Mudokons that came free are weighed first, while they are still to be got at.
std::optional<bool> Bot::PutTheFreedMudokonsFirst(Replanning& re)
{
    std::vector<GoalSpec>& goals = re.mGoals;
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;

    // (the ones come free first, while they are still to be got at)
    if (!mFreed.empty())
    {
        std::set<u32> still;
        for (const auto& entry : order)
        {
            const u32 key = goals[entry.second].second[0].mKey;
            if (mFreed.count(key) != 0)
            {
                still.insert(key);
            }
        }
        mFreed = still;
        std::stable_partition(order.begin(), order.end(), [&](const std::pair<s32, std::size_t>& entry)
                              { return mFreed.count(goals[entry.second].second[0].mKey) != 0; });
    }
    return std::nullopt;
}

// AE, Brewery: a kept way out that is not the path off the way worth the detour is thought out again.
std::optional<bool> Bot::DropAWayOutThatIsNotThePathOffTheWay(Replanning& re)
{
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;

    // (AE, saving them, the Brewery's path 20: not a way out kept from before a path off the way worth the detour was open. The
    // plan [Use WorkWheel#9004 sw116 on, Exit 2737,980 to path 25] was made while the wheel's switch was an errand that let no
    // other way out be had; kept on once it was turned, the way to Secret 27's door (path 15) was never planned, c48 seed 1)
    if (best.mFound && !best.mSteps.empty() && mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 20 &&
        mKeptGoalId.Is(GoalKind::eLeavePath) && !mSideTripExits.empty() && mSideTripExits.count(actions[static_cast<std::size_t>(best.mSteps.back())].mName) == 0)
    {
        Log("the way out kept is not the path off the way: thought out again");
        best = Goap::Plan{};
    }
    return std::nullopt;
}

// Notes what the plan in hand is for (fills bestGoal, bestGoalId, keptOn); a plan in hand empties the goal list.
std::optional<bool> Bot::NoteWhatTheKeptPlanIs(Replanning& re)
{
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;
    std::string& unreachable = re.mUnreachable;
    bool& unreachableSave = re.mUnreachableSave;
    std::string& misses = re.mMisses;
    Goap::Plan& best = re.mBest;

    re.mTookFreed = false;
    re.mBestLetsOut = false;
    re.mBestWastesRing = false;
    re.mBestGainsShrykull = false;
    re.mBestStrandsSaves = false;
    re.mBestLeavesAtHand = false;
    re.mBestGoal = best.mFound ? mKeptGoalName : std::string();
    re.mBestGoalId = best.mFound ? mKeptGoalId : GoalId{};
    re.mMissedSave = false;
    bool& missedSave = re.mMissedSave;
    re.mKeptOn = best.mFound;
    const bool& keptOn = re.mKeptOn;

    misses += unreachable;
    missedSave = missedSave || unreachableSave;
    re.mOpenGoals = order.size();
    if (keptOn)
    {
        order.clear();
    }
    return std::nullopt;
}

} // namespace BotAe
