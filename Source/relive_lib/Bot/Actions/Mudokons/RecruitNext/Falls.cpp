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

// AE, saving them: the follow me when a thing that falls over and over is between it and him, timed for it to come
// under that just after it lands (Bonewerkz' path 3). Said from afar: not done.
std::optional<TaskStep> RecruitTask::TimeTheFollowMeToPassAThingThatFalls(Talking& talking)
{
    Bot& bot = talking.mBot;

    // (AE, saving them: the follow me when a thing that falls over and over is between it and him, timed for it to come
    // under that just after it lands. Measured at Bonewerkz' path 3, #12015 at 1649,149 told from 1597 with the crates of
    // 1618..1642 between: begun 4 to 16 frames before a crate lands it passed under unhurt, sooner or later it was
    // crushed. From further off it is that much sooner, at 1.5 a frame.)
    
    return std::nullopt;
}

} // namespace Bot
