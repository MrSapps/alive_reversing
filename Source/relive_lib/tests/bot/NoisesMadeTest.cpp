#include "../../Bot/Facts/NoisesMade.hpp"
#include <gtest/gtest.h>

namespace Bot {

TEST(NoisesMade, ALeversPullWakesASleepingSligNearAndTurnsAnAwakeOneOnTheScreen)
{
    const u32 noises = NoisesMade::Of(StepNoise::eLeverPulled);
    EXPECT_TRUE(NoisesMade::WakesASleepingSligNear(noises));
    EXPECT_TRUE(NoisesMade::TurnsAnAwakeSlig(noises));
    EXPECT_FALSE(NoisesMade::WakesASleepingSligNear(0));
    EXPECT_FALSE(NoisesMade::TurnsAnAwakeSlig(0));
}

} // namespace Bot
