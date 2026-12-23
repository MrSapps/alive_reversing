#pragma once

#include "../relive_lib/Types.hpp"

class BaseGameObject;

namespace AO {

// The noises things make that Sligs hear (the game's events), as sets: what a Slig makes of each is SligSenses (Hears, WakesFromAFootstep). The game's
// objects broadcast them through here, and the bot asks the same sets of what a step lets a Slig hear.
class NoisesMade final
{
public:
    static constexpr u32 kFootstep = 1;   // the game's kEventNoise: wakes a sleeping Slig that is near
    static constexpr u32 kSuspicious = 2; // kEventSuspiciousNoise: turns an awake Slig on the screen to it
    // The lever's pull makes both, on the last frame of its animation
    static constexpr u32 kLeverPulled = kFootstep | kSuspicious;

    static void Broadcast(u32 noises, BaseGameObject* maker);
    static bool TurnsAnAwakeSlig(u32 noises);
    static bool WakesASleepingSligNear(u32 noises);
};

} // namespace AO
