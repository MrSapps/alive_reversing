#include <gtest/gtest.h>
#include "../GameType.hpp"

int main(int argc, char** argv)
{
    // The core's tests are written with Oddysee's enums: the side of the reader (Bot/World/GameSide.hpp) is Oddysee's unless a test says otherwise (BotSideTests.cpp)
    SetGameType(GameType::eAo);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
