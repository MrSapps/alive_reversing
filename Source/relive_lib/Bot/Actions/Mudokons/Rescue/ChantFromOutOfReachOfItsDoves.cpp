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

#include "Leading.hpp"

namespace Bot {

// AE: its doves waiting for the chant fly off with him within 75 of them: led to its floor no nearer than that, and
// chanted for from there.
std::optional<TaskStep> RescueTask::ChantFromOutOfReachOfItsDoves(Rescuing& r, Leading& leading)
{

    // (AE, saving Mudokons: its doves waiting for the chant, which fly off with him within 75 of them: led to its floor
    // no nearer than that, and chanted for from there. Necrum's path 2, Secret 11: "move to the right of the drill and
    // chant from there to open the portal and get your friends out". Not in a secret past a Scrab, Bot::InScrabSecret:
    // in the Mudanchee vault's path 2, Secret 15, led to 212,1140 the Mudokon was then on a floor he couldn't chant
    // it through from.)
    
    return std::nullopt;
}

} // namespace Bot
