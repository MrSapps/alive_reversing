#include "../../../Planner/DomainHelpers.hpp"

namespace BotAe {

// The live Slig that the map's entry stands for: the last of the Sligs of the world within 40 of where it is (none if it is not seen)
const SligAt* Domain::Builder::LiveSligAt(const World& world, const Entity& e)
{
    const SligAt* live = nullptr;
    for (const SligAt& at : world.mSligs)
    {
        live = std::abs(at.mX - (e.mLive ? e.mLiveX : e.CentreX())) <= 40 && std::abs(at.mY - (e.mLive ? e.mLiveY : e.mY2)) <= 40 ? &at : live;
    }
    return live;
}

} // namespace BotAe
