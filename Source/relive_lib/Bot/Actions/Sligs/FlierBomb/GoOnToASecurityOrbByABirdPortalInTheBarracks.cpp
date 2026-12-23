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

// The Barracks: burst by a security orb on the screen of a bird portal it can get to.
std::optional<TaskStep> FlierBombTask::GoOnToASecurityOrbByABirdPortalInTheBarracks(Flying& fly)
{

    // (AE, saving them, the Barracks: burst by a security orb on the screen of a bird portal it can get to rather
    // than where it is, which the Domain plans as a step of its own (Domain::Builder::Fliers) but the plan of the
    // moment may not have. The Barracks' path 14: let out for the door's switch 218, it pulled the lever of 214 and
    // was burst there, and the orb #5001 over portal #5002 was left with no flying Slig to be had again.)
    
    return std::nullopt;
}

} // namespace Bot
