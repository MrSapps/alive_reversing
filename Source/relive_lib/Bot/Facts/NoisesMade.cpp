#include "NoisesMade.hpp"
#include "../../../AliveLibAO/NoisesMade.hpp"

namespace Bot {

u32 NoisesMade::Of(StepNoise step)
{
    switch (step)
    {
        case StepNoise::eLeverPulled:
            return AO::NoisesMade::kLeverPulled;
    }
    return 0;
}

bool NoisesMade::TurnsAnAwakeSlig(u32 noises)
{
    return AO::NoisesMade::TurnsAnAwakeSlig(noises);
}

bool NoisesMade::WakesASleepingSligNear(u32 noises)
{
    return AO::NoisesMade::WakesASleepingSligNear(noises);
}

} // namespace Bot
