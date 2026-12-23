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

namespace Bot {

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
    return std::nullopt;
}

} // namespace Bot
