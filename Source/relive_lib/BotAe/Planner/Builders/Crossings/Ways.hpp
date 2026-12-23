#pragma once

#include "../../DomainHelpers.hpp"
#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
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
#include "../../DomainHelpers.hpp"
#include "Helpers.hpp"

namespace BotAe {

// What the pieces of Crossings hand on to each other: what the world has to say about the ways from region to region.
struct Domain::Builder::Ways final
{
    const std::vector<std::pair<const Entity*, const BeamArea*>>* mAlarms;   // the motion detectors whose alarm makes a Slig
    const std::vector<AoScrabLift>* mScrabLifts;   // the lifts a Scrab is sent away on

    std::size_t mCrossFrom{};   // where the actions of the crossings begin (made by MakeAnActionOfEachWayBetweenTwoRegions)
};

} // namespace BotAe
