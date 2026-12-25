#pragma once

#include "Facts.hpp"
#include <vector>

// What the View holds of the beast he rides (AO's Elum).
namespace BotCore {

struct Beast final
{
    Cell mCell = -1; // the cell it stands in with nobody on it (-1: none in this path, or he is on it)
    // The bells of the path that bring a beast, while the game has none (BellHammer)
    struct Bell final
    {
        Guid mGuid;
        s32 mSwitch = 0;
    };
    std::vector<Bell> mBells;
    // What a way may do with it: get on where it is, get on anywhere (is the beast all that is lacking?), or nothing ridden at all (a way on his own feet)
    enum class Way : u8
    {
        eAsItIs,
        eAnywhere,
        eOnFoot,
    };
};

} // namespace BotCore
