#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace Bot {

// AE: a path off the way worth the detour before the way on, wherever he is in this path.
std::optional<bool> Bot::LookForASideTripWayOut(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;
    Goap::Plan& withBones = re.mWithBones;
    Goap::Plan& rideOut = re.mRideOut;
    const bool& lookFirst = re.mLookFirst;
    const Goap::Plan& endGame = re.mEndGame;
    const bool& keptOn = re.mKeptOn;

    // (AE, saving them: a path off the way worth the detour before the way on, wherever in this path he is. Its cheap way
    // out only won where it was nearer than the way on: the Mines' path 1 was left for path 2 by the wheels of sw109 from
    // the far end, and path 7's 12 Mudokons, behind the door at 862,1758, were never gone for. The ways on are kept
    // out of the plan by wanting it done already, so the plan's steps still index the actions.)
    Goap::Plan& sideTrip = re.mSideTrip;
    return std::nullopt;
}

} // namespace Bot
