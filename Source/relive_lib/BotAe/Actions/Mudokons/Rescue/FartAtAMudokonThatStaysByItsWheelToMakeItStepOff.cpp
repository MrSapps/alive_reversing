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
#include "Farting.hpp"

namespace BotAe {

// AE: it is on a floor above his and won't walk off a drop: farted at from beside it, so that it steps away from him
// (second table).
std::optional<TaskStep> RescueTask::FartAtAMudokonThatStaysByItsWheelToMakeItStepOff(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;

    // AE, saving them all: following him, but still on a floor above his for a while, the way on from it a drop off its end
    // that it won't walk off (one that stays by its wheel, Mudokon's FindWheel, or at the edge): farted at from beside it,
    // on its side away from the drop, it steps away from him (Brain_4_ListeningToAbe, eBrain4_SteppingBack_3), a cell at a
    // fart, and off. With nowhere to stand on that side, from its own cell: it steps the way it faces, away from where he
    // came from. The Mudomo vault's path 15, the angry worker at its wheel at 1462,360 ("You might have to fart to get him
    // to walk over the edge"): measured, from 1462 the first fart took it to 1437, the second off the edge to 1412,460.
    if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && mud->mFollowing && mPushes < 6)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&, Farting&);
        };
        static const Part kParts[] = {
            // Walks to where he farts from.
            {"RunTheWalkToWhereHeFarts", &RescueTask::RunTheWalkToWhereHeFarts},
            // Waits while the Mudokon steps off.
            {"WaitWhileItStepsAfterTheFart", &RescueTask::WaitWhileItStepsAfterTheFart},
            // Notes where the Mudokon is after it was farted at.
            {"NoteWhereItStoodAfterTheFart", &RescueTask::NoteWhereItStoodAfterTheFart},
            // Its cell and the portal's.
            {"FindTheCellsOfItAndItsPortal", &RescueTask::FindTheCellsOfItAndItsPortal},
            // Once begun, while it is on that floor: he is up there with it; when it left it, the push is over.
            {"GiveUpWhenItLeftItsFloor", &RescueTask::GiveUpWhenItLeftItsFloor},
            // Walks to where it stands by its wheel and farts at it, to make it step off.
            {"FartItOffTheWheel", &RescueTask::FartItOffTheWheel},
        };
        Farting farting{r};
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(r, farting))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

