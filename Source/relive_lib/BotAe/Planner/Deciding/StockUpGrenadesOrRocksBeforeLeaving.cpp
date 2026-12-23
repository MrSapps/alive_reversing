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

#include "Leaving.hpp"
#include "Stocking.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AO: with no grenades, a boom machine here is stocked up at first; with no rocks, a sack of rocks is hopped into.
std::optional<bool> Bot::StockUpGrenadesOrRocksBeforeLeaving(Replanning& re, Leaving& leaving)
{
    std::vector<Goap::Action>& actions = re.mActions;
    const bool& stockKills = leaving.mStockKills;

    for (std::size_t i = 0; !mIsAe && !mWorld.ThrowablesAreMeat() && !stockKills && i < actions.size(); i++)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<StockingVerdict> (Bot::*mAsk)(Replanning&, Stocking&);
        };
        static const Part kParts[] = {
            // The action to look at, and what it does.
            {"TakeTheStepOfTheStockUp", &Bot::TakeTheStepOfTheStockUp},
            // A sack kept from giving by a rock in the air: thought again once it has come down or is gone.
            {"WaitForARockInTheAirToComeDown", &Bot::WaitForARockInTheAirToComeDown},
            // A rock at rest, the sack's own or the one thrown down: picked up, up to what the sack gives at a time.
            {"PickUpTheRockThatCameToRest", &Bot::PickUpTheRockThatCameToRest},
            // Only the actions that give rocks or grenades are looked at.
            {"SkipAnActionThatStocksUpNothing", &Bot::SkipAnActionThatStocksUpNothing},
            // How many the step gives.
            {"CountWhatTheStepGives", &Bot::CountWhatTheStepGives},
            // Whether the sack is a boom machine or a plain sack of rocks.
            {"FindWhatKindOfSackItIs", &Bot::FindWhatKindOfSackItIs},
            // Whether the step is a hop into a sack.
            {"NoteWhetherTheStepHopsIntoASack", &Bot::NoteWhetherTheStepHopsIntoASack},
            // He has enough already: grenades in hand and not too few, or the sack's rocks.
            {"SkipWhenHeHasEnoughAlready", &Bot::SkipWhenHeHasEnoughAlready},
            // What the stock-up is to make true; the way out spends first what it needs, and a rock in hand is thrown down first.
            {"WorkOutWhatToStockUpFor", &Bot::WorkOutWhatToStockUpFor},
            // When a rock is thrown down first: the actions that spend a rock are left out, except for that one.
            {"LeaveOutTheActionsThatSpendARockWhenOneIsThrownDown", &Bot::LeaveOutTheActionsThatSpendARockWhenOneIsThrownDown},
            // Looks for the plan that stocks up.
            {"FindThePlanToStockUp", &Bot::FindThePlanToStockUp},
            // A rock lying where it cannot be got to: the sack again, not nothing.
            {"HopIntoTheSackAgainWhereTheRockLiesOutOfReach", &Bot::HopIntoTheSackAgainWhereTheRockLiesOutOfReach},
            // AO: a boom machine or plain sack, which is only a hedge, is not gone for if its way crosses the floor of a Slig
            // that is awake.
            {"SkipAStockUpWhoseWayCrossesTheFloorOfAnAwakeSlig", &Bot::SkipAStockUpWhoseWayCrossesTheFloorOfAnAwakeSlig},
            // AO: nor one whose way is a run from a Slog it wakes.
            {"SkipAStockUpWhoseWayRunsFromASlog", &Bot::SkipAStockUpWhoseWayRunsFromASlog},
            // AO: nor a plain sack of rocks whose way goes on foot over the screen of a Slig in the background that shoots into
            // the foreground.
            {"SkipARockSackWhoseWayGoesOverTheScreenOfABackgroundSlig", &Bot::SkipARockSackWhoseWayGoesOverTheScreenOfABackgroundSlig},
            // The stock-up is the plan: grenades before leaving, or rocks.
            {"TakeTheStockUpAsThePlan", &Bot::TakeTheStockUpAsThePlan},
        };
        Stocking stocking{re, &leaving, i};
        bool stop = false;
        for (const Part& part : kParts)
        {
            const std::optional<StockingVerdict> verdict = (this->*part.mAsk)(re, stocking);
            if (verdict)
            {
                stop = *verdict == StockingVerdict::eStopStockingUp;
                break;
            }
        }
        if (stop)
        {
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

