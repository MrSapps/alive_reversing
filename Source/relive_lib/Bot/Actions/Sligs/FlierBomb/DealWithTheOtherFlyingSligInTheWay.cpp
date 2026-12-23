#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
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

#include "Flying.hpp"

namespace Bot {

// The other flying Slig on the screen: hung for, ambushed, thrown at, or gone round.
std::optional<TaskStep> FlierBombTask::DealWithTheOtherFlyingSligInTheWay(Flying& fly)
{
    const FlierAt*& foe = fly.mFoe;

    if (foe)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // One that hangs still is thrown at from beside it, or passed.
            {"HangForTheOtherFlyingSligThatHangsStill", &FlierBombTask::HangForTheOtherFlyingSligThatHangsStill},
            // Zulag 2 (AE, saving them): the patrol over the cage, which #2005's flying Slig on its way to #2002 is not to bomb
            // out of turn.
            {"NoteWhetherItIsZulagTwosCagePatrol", &FlierBombTask::NoteWhetherItIsZulagTwosCagePatrol},
            // Where it waits for the other without being hit: a place it cannot hit from, out of its fire.
            {"AmbushTheOtherFlyingSligWhereItCannotHitIt", &FlierBombTask::AmbushTheOtherFlyingSligWhereItCannotHitIt},
            // In reach of the other with its back turned: the grenade is thrown; otherwise the way is found anew.
            {"ThrowAtTheOtherWhereTheGrenadeMeetsIt", &FlierBombTask::ThrowAtTheOtherWhereTheGrenadeMeetsIt},
            // Behind it or coming at it: on past, or kept under.
            {"FlyBehindTheOtherAndThrowWhereTheGrenadeComesDownOnIt", &FlierBombTask::FlyBehindTheOtherAndThrowWhereTheGrenadeComesDownOnIt},
            // It is coming: a place to wait that is safe.
            {"BackOffRoundToComeOntoTheOthersScreenFromBehind", &FlierBombTask::BackOffRoundToComeOntoTheOthersScreenFromBehind},
            // What is done about the other flying Slig, said once.
            {"SayWhatIsDone", &FlierBombTask::SayWhatIsDone},
            // At rest and turned away from it: turned.
            {"TurnToTheOther", &FlierBombTask::TurnToTheOther},
            // The cage patrol: waited at; otherwise steered past.
            {"StayAtTheCagePatrolOrSteerPast", &FlierBombTask::StayAtTheCagePatrolOrSteerPast},
        };
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace Bot

