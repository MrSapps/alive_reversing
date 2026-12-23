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

namespace Bot {

// AE: it is on a floor above his and won't walk off a drop: farted at from beside it, so that it steps away from him
// (second table).
std::optional<TaskStep> RescueTask::FartAtAMudokonThatStaysByItsWheelToMakeItStepOff(Rescuing& r)
{

    // AE, saving them all: following him, but still on a floor above his for a while, the way on from it a drop off its end
    // that it won't walk off (one that stays by its wheel, Mudokon's FindWheel, or at the edge): farted at from beside it,
    // on its side away from the drop, it steps away from him (Brain_4_ListeningToAbe, eBrain4_SteppingBack_3), a cell at a
    // fart, and off. With nowhere to stand on that side, from its own cell: it steps the way it faces, away from where he
    // came from. The Mudomo vault's path 15, the angry worker at its wheel at 1462,360 ("You might have to fart to get him
    // to walk over the edge"): measured, from 1462 the first fart took it to 1437, the second off the edge to 1412,460.
    
    return std::nullopt;
}

} // namespace Bot

