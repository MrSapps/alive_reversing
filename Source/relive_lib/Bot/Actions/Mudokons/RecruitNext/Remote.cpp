#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// Said from afar (the hello, SetRemote): from a ledge over its floor a line is said at a time, in the quiet of the
// Sligs, up to four thousand frames; then the errand fails with its cause.
std::optional<TaskStep> RecruitTask::WaitForQuietForAWordFromALedge(Talking& talking)
{

    // (AE, saving them: from a ledge over its floor too, where HoldForSlig leaves him be, a line at a time: with its
    // answer some 25 frames on, 30 of quiet will do, and a hello is listened to for 540 frames, so the follow me can
    // wait for the next time the Slig is off the screen. A Slig shoots a Mudokon that speaks on Abe's screen with
    // it facing it, wherever it is on its floor (Slig::Brain_Walking). The Mines' path 5: talked to from the ledge
    // of 2312,620, #9000 at 2487 was shot by Slig 8000 from 2587 for its answer to the follow me.)
    
    return std::nullopt;
}

} // namespace Bot
