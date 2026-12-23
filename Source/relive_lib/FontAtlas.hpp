#pragma once

#include "Types.hpp"
#include <string>

struct Font_AtlasEntry final
{
    u8 x;
    u8 mY;
    u8 mWidth;
    u8 mHeight;
    std::string mCharName;
};
