#pragma once

#include "../../../Planner/DomainHelpers.hpp"
#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"
#include "GuessCost.hpp"

namespace BotAe {

// What the pieces of SligBursts hand on to each other: which Slig it is for (none: every one).
struct Domain::Builder::Bursts final
{
    u32 mOnlySlig;   // the one Slig to offer for, 0 for every one

};

} // namespace BotAe
