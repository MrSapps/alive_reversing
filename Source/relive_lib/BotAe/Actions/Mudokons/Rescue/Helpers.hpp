#pragma once

#include "../../../Bot.hpp"
#include "../../../Domain.hpp"

namespace BotAe {

// (AE, saving them) A cell on the portal's screen level with it, out of reach of its doves (BirdPortal::IsScaredAway: 75
// by its scale from its left), not on a trap door or a lift: where a Mudokon waits for the chant and he chants from
bool DovesSpot(const NavGraph& g, const World& w, s32 n, s32 cam, s32 left, s32 py, s32 scale, s32 minOff);

// (AO) A Mudokon on a floor he has no way onto by any way at all, shut or not: told from its screen (Domain's askFrom)
bool AoNoWayOnto(const Bot& bot, const Entity& mud);

} // namespace BotAe
