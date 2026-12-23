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

// A new action begins: say the goal and the plan in the log and note when it began; hold back one of two goals that
// undo each other (AO); give a goal up that was set out on too many times with no Mudokon saved (AE).
std::optional<bool> Bot::NoteTheGoalBegunAndGiveUpGoalsSetOutOnTooOften(Replanning& re)
{
    const Goap::Action& first = *re.mFirst;

    if (first.mName != mTaskAction)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<bool> (Bot::*mAsk)(Replanning&);
        };
        static const Part kParts[] = {
            // The log says the goal and the plan; a new goal notes when and where it began.
            {"SayWhatIsBeginningAndNoteWhenItBegan", &Bot::SayWhatIsBeginningAndNoteWhenItBegan},
            // AO, saving them: two goals whose plans undo each other, set out on by turns with nothing changed: one is held back
            // until something changes, then given up.
            {"HoldBackOneOfTwoGoalsThatUndoEachOther", &Bot::HoldBackOneOfTwoGoalsThatUndoEachOther},
            // AE, saving them: a Mudokon goal set out on too many times with no Mudokon saved meanwhile is given up in this path.
            {"GiveUpAGoalSetOutOnTooOftenWithNoMudokonSaved", &Bot::GiveUpAGoalSetOutOnTooOftenWithNoMudokonSaved},
        };
        for (const Part& part : kParts)
        {
            if (const std::optional<bool> done = (this->*part.mAsk)(re))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

