#include "stdafx_ao.h"
#include "PathData.hpp"
#include "../relive_lib/LevelRegistry.hpp"
#include "../relive_lib/MapWrapper.hpp"
#include <stdio.h>

namespace AO {

// The original game's short names of its levels and the names of their files (the pause menu and the demo files still go by them)
struct LevelCodes final
{
    const char_type* mCode;
    const char_type* mCdName;
};

static const LevelCodes kLevelCodes[16] = {
    {"S1", "S1.LVL;1"},
    {"R1", "R1.LVL;1"},
    {"L1", "L1.LVL;1"},
    {"F1", "F1.LVL;1"},
    {"F2", "F2.LVL;1"},
    {"E1", "E1.LVL;1"},
    {"E2", "E2.LVL;1"},
    {nullptr, nullptr},
    {"D1", "D1.LVL;1"},
    {"D2", "D2.LVL;1"},
    {"C1", "\\C1.LVL;1"},
    {nullptr, nullptr},
    {"R6", "\\R6.LVL;1"},
    {"R2", "R2.LVL;1"},
    {"F4", "\\F4.LVL;1"},
    {"D7", "\\D7.LVL;1"},
};

s32 Path_Format_CameraName(char_type* pNameBuffer, EReliveLevelIds level, s16 path, s16 camera)
{
    if (LevelRegistry::IsModLevel(level))
    {
        // A mod level has no code of the original game: its name's first two letters
        const std::string name = LevelRegistry::Name(level);
        return ::sprintf(pNameBuffer, "%c%cP%02dC%02d.CAM", static_cast<char_type>(toupper(name[0])), static_cast<char_type>(toupper(name.size() > 1 ? name[1] : '_')), path, camera);
    }
    return ::sprintf(pNameBuffer, "%sP%02dC%02d.CAM", kLevelCodes[static_cast<s32>(MapWrapper::ToAO(level))].mCode, path, camera);
}

const char_type* CdLvlName(EReliveLevelIds lvlId)
{
    return kLevelCodes[static_cast<s32>(MapWrapper::ToAO(lvlId))].mCdName;
}

const char_type* Path_Get_Lvl_Name(EReliveLevelIds lvlId)
{
    return kLevelCodes[static_cast<s32>(MapWrapper::ToAO(lvlId))].mCode;
}

} // namespace AO
