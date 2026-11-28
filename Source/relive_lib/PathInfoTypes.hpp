#pragma once

#include "Types.hpp"
#include <string>

// Which throwable Abe finds on a path ("throwable" in path.json). A game has the ones it has: AO has no bone
enum class PathThrowable : u8
{
    eNone,
    eRock,
    eMeat,
    eBone,
    eGrenade,
};

// What a level says of itself ("level_info.json"); every path of the level carries a copy
struct LevelInfo final
{
    s16 mReverb = 0;
    s16 mBackgroundMusic = -1;
    // The Mudokons of the level: all of them, how many saved make the good ending and how many killed the bad one, and (AE) how many are in the level
    s32 mMudsTotal = 0;
    s32 mMudsGoodEnding = 0;
    s32 mMudsBadEnding = 0;
    s32 mMudsInLevel = 0;
};

// "rock", "meat", "bone", "grenade" or "none" (anything else is logged as being from `where` and is none)
PathThrowable PathThrowableFromString(const std::string& name, const char* where);
