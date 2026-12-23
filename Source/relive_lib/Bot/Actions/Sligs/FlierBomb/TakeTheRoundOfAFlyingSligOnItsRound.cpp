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

// A flying Slig on its round: waited for where it never sees him, thrown at when it passes under the grenade.
std::optional<TaskStep> FlierBombTask::TakeTheRoundOfAFlyingSligOnItsRound(Flying& fly)
{

    // (AE, saving them: a flying Slig on its round, a patrol with no Slig bound near its track to pause at, laps its closed track like a
    // clock, 6 pixels a frame, and sees him only on his screen facing his side with nothing between. It throws only from a stand-off of
    // its track. So: wait where it has no stand-off and never sees him, and throw the frame a grenade is where it will be. The foe
    // is made when its screen has been shown once. Zulag 11: from the tunnel over its right shaft, left off the tunnel's wall and down
    // the shaft as it climbs it: the grenade and the foe gone together, ours alive, f1048675.)
    
    return std::nullopt;
}

} // namespace Bot

