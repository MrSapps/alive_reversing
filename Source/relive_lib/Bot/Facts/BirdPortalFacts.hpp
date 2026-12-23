#pragma once

#include "../NavGraph.hpp"
#include "../World.hpp"
#include <string>

namespace Bot {

// What scatters the doves of an idle bird portal in Oddysee (AO), from the game's own rule (BirdPortal::IdlePortal_1, PortalStates 1): a Slig
// that shoots (kEventShooting), a thing of the types BirdPortal::ScaresDoves names near it (called here, the very function the game's
// IsScaredAway calls), or his chant with something near to possess (not looked at here: the chant is his to hold back). A portal is made
// anew each time its screen is loaded (its destructor calls TLV_Reset), so a trip off its screen brings the doves back; what keeps them
// from staying is one of these, and that is what is named when they go again.
class BirdPortalFacts final
{
public:
    // What would scatter the doves of the portal now, "" for nothing the bot can see, else words for the log
    // ("a Slig shoots on its screen", "a Slig stands 40 off it"). Abe himself is not named: he comes near it to chant, which is not the cause.
    static std::string ScattersNow(const World& world, const NavGraph& nav, const NavFeature& portal);
};

} // namespace Bot
