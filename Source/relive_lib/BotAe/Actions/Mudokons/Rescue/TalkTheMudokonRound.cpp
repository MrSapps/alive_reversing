#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Rescuing.hpp"
#include "Helpers.hpp"
#include "Talking.hpp"

namespace BotAe {

// Not with him (yet, or any more): talked round: told from a far cell, led under it, or the talk (recruit) itself
// (second table: 4 parts).
std::optional<TaskStep> RescueTask::TalkTheMudokonRound(Rescuing& r)
{
    const Entity*& mud = r.mMud;
    const bool& bringing = r.mBringing;
    const bool& byXThere = r.mByXThere;

    if (!mud->mFollowing && mPhase < RescuePhase::eChant && !mud->mBlind && !bringing && !byXThere && !mWary)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&, Talking&);
        };
        static const Part kParts[] = {
            // Not with Abe (yet, or any more): where the Mudokon stands, to talk it round.
            {"FindWhereItStands", &RescueTask::FindWhereItStands},
            // AO: one on a floor he has only a far way onto, told from a cell of its screen off its floor (AoFarTellCells).
            {"FindTheCellsToTellItFromInAo", &RescueTask::FindTheCellsToTellItFromInAo},
            // AE, the Barracks, and AO: one on a ledge or floor he has no way onto, off his screen: onto its screen first, where
            // it is told from.
            {"GoOntoItsScreenFirst", &RescueTask::GoOntoItsScreenFirst},
            // Starts the Follow me that brings it along: said from where he is, or from under its ledge.
            {"StartTellingItToFollow", &RescueTask::StartTellingItToFollow},
            // Says it, and what comes of it.
            {"TellItAndSeeWhatItDoes", &RescueTask::TellItAndSeeWhatItDoes},
        };
        Talking talking{r};
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(r, talking))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

