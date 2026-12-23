#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"

#include "Helpers.hpp"

namespace Bot {
// (AE, saving them, the Brewery: a Mudokon that follows him, but that a shut door keeps from him: no walk, drop or lift
// from it to him with the switches as they are now. Not waited for while he leads: a follower stood still gives up
// following after 540 frames (Mudokon's stand idle timer), so the ones that could come were lost while he waited 600
// for it. Zulag 13 (path 20): wired #1012/#1013 shut in at 2437,1260 by the slam door of 2462 (switch 150), he waited
// for them at the lift of 2912 for good; "free them with the bottom right pressure plate" later.)
// (over: switches as they would be after a trip of his to a foot switch, PlateTrip)
bool ShutAwayFromHim(Bot& bot, const NavGraph& nav, const Entity& mud, s32 abeNode, const std::map<s32, s32>* over)
{
    return false;
}

} // namespace Bot
