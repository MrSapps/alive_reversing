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

// AE, saving them: the orb is blown up by the flying Slig's grenade, from beside it and over it, never from under it.
std::optional<TaskStep> FlierBombTask::BlowUpTheOrbWithAGrenadeInAE(Flying& fly)
{

    
    return std::nullopt;
}

} // namespace Bot
