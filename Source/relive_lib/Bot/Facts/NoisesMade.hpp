#pragma once

#include "../../Types.hpp"

// What a step lets a Slig hear: the sets of noises the game's own objects make, asked of the bot. The answers are the game's: each is a call of
// AliveLibAO/NoisesMade, which the objects broadcast through.
namespace Bot {

enum class StepNoise : u8
{
    eLeverPulled, // in Oddysee the lever's last frame is heard by Sligs (a sleeping one near wakes, an awake one on the screen turns to it)
};

class NoisesMade final
{
public:
    // The set of noises (the game's) the step makes
    static u32 Of(StepNoise step);
    // An awake Slig on the screen, at the scale of the noise, turns to it
    static bool TurnsAnAwakeSlig(u32 noises);
    // A sleeping Slig within its wake-up distance of the noise wakes
    static bool WakesASleepingSligNear(u32 noises);
};

} // namespace Bot
