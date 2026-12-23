#include "NoisesMade.hpp"
#include "../relive_lib/Events.hpp"

namespace AO {

void NoisesMade::Broadcast(u32 noises, BaseGameObject* maker)
{
    // (in the order the game's objects have always made them)
    if ((noises & kFootstep) != 0)
    {
        EventBroadcast(Event::kEventNoise, maker);
    }
    if ((noises & kSuspicious) != 0)
    {
        EventBroadcast(Event::kEventSuspiciousNoise, maker);
    }
}

bool NoisesMade::TurnsAnAwakeSlig(u32 noises)
{
    return (noises & kSuspicious) != 0;
}

bool NoisesMade::WakesASleepingSligNear(u32 noises)
{
    return (noises & kFootstep) != 0;
}

} // namespace AO
