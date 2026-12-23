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

// AO: the goals one plan's Slig kills are weighed against, and the Sligs there are.
std::optional<bool> Bot::FindTheGoalsOneSligsKillsAreWeighedAgainst(Replanning& re)
{
    std::vector<GoalSpec>& goals = re.mGoals;

    re.mPlansFound = 0;
    // (AO, saving them: the goals one plan's Slig kills are weighed against, and the Sligs there are, PlanSparingWantedSligs)
    std::vector<std::vector<Goap::Fact>>& aloneGoals = re.mAloneGoals;
    std::set<u32>& sligKeys = re.mSligKeys;
    if (!mIsAe && SavesMudokons())
    {
        for (const auto& g : goals)
        {
            aloneGoals.push_back(g.second);
        }
        for (const s32 sw : mLevel.Wanted(mAbe.mPath))
        {
            if (mWorld.Switch(sw) == 0)
            {
                aloneGoals.push_back({{Key::Switch(sw), 1}});
            }
        }
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eSlig && !e.mGone)
            {
                sligKeys.insert(Key::Mud(e.mId));
            }
        }
    }
    return std::nullopt;
}

// AO: a save with no plan only for being further than a screen off: planned again with those Slig facings trusted.
std::optional<bool> Bot::PlanAgainWithFarPairsOfSligsTrusted(Replanning& re)
{
    BaseMap& map = re.mMap;
    const PathKnowledge*& know = re.mKnow;
    const s32& abeNode = re.mAbeNode;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<GoalSpec>& goals = re.mGoals;
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;
    const bool& keptOn = re.mKeptOn;

    // (AO, saving them: a save with no plan from here where a pair of Sligs that spare each other as the map has them face was refused
    // only for being further than a screen off (Domain::mFarGuessed): planned again with those facings trusted (World::mFarGuess).
    // The way there of that plan, as far as it goes by this domain's actions, is its plan from here: once there, it is planned
    // again from what is seen. And it counts for the plans that would strand it (StrandsSaves). The Rupture Farms return's path
    // 15: #13011 and #14006, under the pairs of Sligs of cams 13 and 14, had no plan from cam 4, and the one-way trip west went
    // first.)
    std::map<u32, std::vector<Goap::Fact>>& guessedWays = re.mGuessedWays;
    std::vector<std::vector<Goap::Fact>>& guessedSaves = re.mGuessedSaves;
    std::vector<Goap::Action>& guessActions = re.mGuessActions;
    if (!keptOn && !mIsAe && SavesMudokons() && mKnow && domain.mFarGuessed)
    {
        mWorld.mFarGuess = true;
        const Domain guess = BuildDomain(know, abeNode);
        mWorld.mFarGuess = false;
        const std::set<std::string> sideTrips = mSideTripExits;
        guessActions = UsableActions(map, guess);
        mSideTripExits = sideTrips;
        for (std::size_t i = 0; i < goals.size(); i++)
        {
            const auto& g = goals[i];
            if (!g.mId.Is(GoalKind::eSaveMud) || Goap::Planner::Short(domain.mStart, g.second, actions) >= 0)
            {
                continue;
            }
            const Goap::Plan gp = Goap::Planner::Find(guess.mStart, g.second, guessActions);
            const std::vector<Goap::Fact> way = gp.mFound ? Domain::GuessedWay(domain.mStart, gp, guessActions, actions) : std::vector<Goap::Fact>{};
            // (with a way out after it all, by the guess: the way there alone may have none in this domain, which knows no way on
            // past the Sligs it can't plan for)
            const bool out = gp.mFound && !way.empty() && Goap::Planner::Find(Goap::Planner::Apply(guess.mStart, gp, guessActions), {{Key::kExited, 1}}, guessActions).mFound;
            const s32 est = !out ? -1 : Goap::Planner::Short(domain.mStart, way, actions);
            if (est >= 0)
            {
                guessedWays[g.second[0].mKey] = way;
                guessedSaves.push_back(g.second);
                // (looked at with the others: the "can't be had from here" left it out)
                order.push_back({est + gp.mCost + kGuessedWayCost, i});
            }
        }
        std::stable_sort(order.begin(), order.end());
    }
    return std::nullopt;
}

// AE, Brewery: what a Mudokon is wanted for is had another way only by actions that have not failed yet.
std::optional<bool> Bot::LeaveOutActionsThatFailedBefore(Replanning& re)
{
    std::vector<Goap::Action>& actions = re.mActions;

    // (AE, saving them, the Brewery: what a Mudokon is wanted for is had another way, once it is saved, only by actions that
    // haven't failed yet. Zulag 10's wheels of sw205 (the only way out, door 2037,1180) take #16003 and #16004, or #16005 and #11000
    // with sw62 off, and Lever#4000 of 62 is under its own drill ("the drill leaves no time to get through"): #16003 and
    // #16004 were saved first, the wheels could no longer be worked, STUCK at 512,880, nec/smg33. The walkthrough: "take
    // them right to the wheels first and Work them all at once".)
    // (AE, saving them, FeeCo's path 5: a Mudokon is left as it is only for what the way out needs, Domain::WantedAsItIs)
    re.mOnlyWhatWasUsed = mIsAe && SavesMudokons() && mWorld.mFeeco && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) && mAbe.mPath == 5;
    std::vector<Goap::Action>& unfailed = re.mUnfailed;
    re.mBrewSpare = mIsAe && SavesMudokons() && mWorld.mBrewery;
    const bool& brewSpare = re.mBrewSpare;
    for (const Goap::Action& a : brewSpare ? actions : std::vector<Goap::Action>{})
    {
        const auto failed = mFailedTotal.find(a.mName);
        if (failed == mFailedTotal.end() || failed->second <= 0)
        {
            unfailed.push_back(a);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
