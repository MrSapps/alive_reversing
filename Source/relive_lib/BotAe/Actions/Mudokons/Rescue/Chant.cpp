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
#include "Chanting.hpp"

namespace BotAe {

// Chant: the Mudokon is at the portal, he chants (a shut trap door, the doves, standing up, the wait).
std::optional<TaskStep> RescueTask::Chant(Rescuing& r)
{

    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&, Chanting&);
    };
    static const Part kParts[] = {
        // AO, saving them, a Shrykull portal's group: one led to its floor only is told to wait there, not chanted for: the chant
        // for the last one takes it in too.
        {"WaitByThePortalWhereAGroupIsLeftToTheLastOne", &RescueTask::WaitByThePortalWhereAGroupIsLeftToTheLastOne},
        // Crouched (come back onto the portal's screen with a roll) he can't chant: up first.
        {"StandUpToChant", &RescueTask::StandUpToChant},
        // AO, saving them: its brain isn't read as AE's is, so an open portal of its own is taken for it being on its way
        // (Brain_6_Escape).
        {"SeeWhetherItsPortalIsOpen", &RescueTask::SeeWhetherItsPortalIsOpen},
        // No portal: its birds have been scared off (Abe came too close): off its screen and back, or out of reach of the doves
        // with it.
        {"BringItsBirdsHomeWhenNoPortalOpens", &RescueTask::BringItsBirdsHomeWhenNoPortalOpens},
        // Chanting did not send the Mudokon through: gives up.
        {"GiveUpWhenTheChantSendsItNowhere", &RescueTask::GiveUpWhenTheChantSendsItNowhere},
        // Chants.
        {"ChantForIt", &RescueTask::ChantForIt},
    };
    Chanting chanting{r};
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(r, chanting))
        {
            return *done;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

