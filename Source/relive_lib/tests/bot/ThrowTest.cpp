#include "TestWorld.hpp"

TEST(Throw, IsAimedWithTheDirectionHeld)
{
    EXPECT_EQ(Throw::AimBits(ThrowSpot::eUp, false), static_cast<u32>(Btn::eUp));
    EXPECT_EQ(Throw::AimBits(ThrowSpot::eDown, true), static_cast<u32>(Btn::eDown));
    // Forward is the way he faces, the lob the other way
    EXPECT_EQ(Throw::AimBits(ThrowSpot::eForward, false), static_cast<u32>(Btn::eRight));
    EXPECT_EQ(Throw::AimBits(ThrowSpot::eForward, true), static_cast<u32>(Btn::eLeft));
    EXPECT_EQ(Throw::AimBits(ThrowSpot::eLob, false), static_cast<u32>(Btn::eLeft));
    EXPECT_EQ(Throw::AimBits(ThrowSpot::eCrouched, true), static_cast<u32>(Btn::eLeft));
}

TEST(Throw, TheFirstPressTakesItInHandAndTheSecondLetsGo)
{
    const Prim inHand = Throw::TakeInHand();
    EXPECT_EQ(inHand.mBits, static_cast<u32>(Btn::eThrow));
    EXPECT_EQ(inHand.mFrames, 8);
    const Prim letGo = Throw::LetGo(ThrowSpot::eForward, false);
    EXPECT_EQ(letGo.mBits, static_cast<u32>(Btn::eThrow | Btn::eRight));
    EXPECT_EQ(letGo.mFrames, 6);
}
