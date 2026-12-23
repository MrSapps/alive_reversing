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

// The log says the goal and the plan; a new goal notes when and where it began.
std::optional<bool> Bot::SayWhatIsBeginningAndNoteWhenItBegan(Replanning& re)
{
    std::string& misses = re.mMisses;
    std::string& bestGoal = re.mBestGoal;

    Log("goal " + bestGoal + " plan=[" + mPlanText + "]" + (misses.empty() ? "" : " (no plan for: " + misses + ")"));
    if (bestGoal != mGoalBegun)
    {
        mGoalBegun = bestGoal;
        mGoalBegunFrame = mAbe.mFrame;
        mGoalBegunScreen = ScreenKey();
    }
    return std::nullopt;
}

// AE, saving them: a Mudokon goal set out on too many times with no Mudokon saved meanwhile is given up in this path.
std::optional<bool> Bot::GiveUpAGoalSetOutOnTooOftenWithNoMudokonSaved(Replanning& re)
{
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    const Goap::Action& first = *re.mFirst;

    const bool ownRescue = mWorld.mFeeco && best.mSteps.size() == 1 && first.mName.rfind("Rescue Mudokon#" + bestGoal.substr(13) + " ", 0) == 0;
    if (mIsAe && SavesMudokons() && bestGoalId.Is(GoalKind::eSaveMud) && !ownRescue)
    {
        if (mWorld.mRescued != mGoalStartsRescued)
        {
            mGoalStartsRescued = mWorld.mRescued;
            mGoalStarts.clear();
        }
        const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
        bool givenUpHere = false;
        for (const auto& g : mGoalsGivenUp)
        {
            givenUpHere = givenUpHere || g.first == here;
        }
        const s32 starts = ++mGoalStarts[{here, bestGoal}];
        // (nor one whose first step has failed three times over with no Mudokon saved since: Bonewerkz' path 7, Secret 22,
        // "Cross teleport 62,360->212,460" refused (the walk to it banned) from 862,1141 every 1,200 frames, the way out
        // and the goal by turns for good)
        const auto firstFails = mFailedTotal.find(first.mName);
        const bool firstFailing = firstFails != mFailedTotal.end() && firstFails->second >= 3 && starts >= 3;
        if ((firstFailing || starts >= (givenUpHere ? kGoalStartsMax / 2 : kGoalStartsMax)) && !MayGiveUp(mOthersHavePlans ? 1 : 0, false))
        {
            // (AE, saving them: with nothing else to do it is kept at, the count started again, and said now and then)
            if (starts % 10 == 0)
            {
                Log("not giving up on " + bestGoal + ": set out on " + std::to_string(starts) + " times, but no other goal and no way out has a plan");
            }
        }
        else if (firstFailing || starts >= (givenUpHere ? kGoalStartsMax / 2 : kGoalStartsMax))
        {
            Log("giving up on " + bestGoal + ": set out on " + std::to_string(starts) + " times with no Mudokon saved meanwhile");
            mGoalsGivenUp.insert({here, bestGoal});
            mGoalStarts.erase({here, bestGoal});
        }
    }
    return std::nullopt;
}

} // namespace BotAe
