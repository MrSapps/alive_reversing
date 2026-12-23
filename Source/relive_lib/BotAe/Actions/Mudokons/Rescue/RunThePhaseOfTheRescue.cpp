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

namespace BotAe {

// Looks at the phase and does what it says: one rule for each phase (second table).
std::optional<TaskStep> RescueTask::RunThePhaseOfTheRescue(Rescuing& r)
{

    switch (mPhase)
    {
        case RescuePhase::eLeadItToThePortal: // to the portal
            return LeadItToThePortal(r);
        case RescuePhase::eLetItCatchUp: // let it catch up
            return LetItCatchUp(r);
        case RescuePhase::eStartOverFromOffTheScreen: // back from off its screen: start over
            return StartOverFromOffTheScreen(r);
        case RescuePhase::eWaitUntilItIsDownFromTheTrapDoors: // led onto the trap doors: till it is down on the portal's floor, then chant
            return WaitUntilItIsDownFromTheTrapDoors(r);
        case RescuePhase::eGoBackOntoTheScreen: // off the portal's screen: back onto it
            return GoBackOntoTheScreen(r);
        case RescuePhase::eChantAfterComingBack: // back: chant
            return ChantAfterComingBack(r);
        case RescuePhase::eGoOffTheScreenOutOfReachOfTheDoves: // (AE) out of reach of the doves with it: it is told to wait, and he goes off the screen alone
            return GoOffTheScreenOutOfReachOfTheDoves(r);
        case RescuePhase::eComeBackToACellOutOfReachOfTheDoves: // (AE) off its screen: back to a cell out of reach, then chant
            return ComeBackToACellOutOfReachOfTheDoves(r);
        case RescuePhase::eLeadItToTheLeverOfTheSwitchThatShutsTheWay: // (AE, the Brewery) led to the lever of a switch that shuts the way: with them all in by him, it flipped
            return LeadItToTheLeverOfTheSwitchThatShutsTheWay(r);
        default: // chant
            return Chant(r);
    }
    return std::nullopt;
}

} // namespace BotAe

