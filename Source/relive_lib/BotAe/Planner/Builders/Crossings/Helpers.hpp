#pragma once

#include "../../DomainHelpers.hpp"

namespace BotAe {

// An edge that comes down from over a floor onto the side of an open gate across it that the gate's lever is on,
// anywhere but where that lever is pulled from
bool GateLeverFar(const NavGraph& nav, const World& world, const NavEdge& e);

// Whether a thing a lever drops from the ceiling lands on the beat of this Slig, awake, the lever off its floor
// (Builder::SligSmashes)
bool SmashableSlig(const NavGraph& nav, const World& world, const Entity& slig);

} // namespace BotAe
