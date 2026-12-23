#pragma once

#include "../relive_lib/Types.hpp"
#include "../relive_lib/FmvInfo.hpp"
#include "../relive_lib/PathData.hpp"
#include <vector>
#include <string>

enum class EReliveLevelIds : s16;

struct CollisionInfo;

namespace AO {

enum class LevelIds : s16
{
    eNone = -1,
    eMenu_0 = 0,
    eRuptureFarms_1 = 1,
    eLines_2 = 2,
    eForest_3 = 3,
    eForestTemple_4 = 4,
    eStockYards_5 = 5,
    eStockYardsReturn_6 = 6,
    eRemoved_7 = 7,
    eDesert_8 = 8,
    eDesertTemple_9 = 9,
    eCredits_10 = 10,
    eRemoved_11 = 11,
    eBoardRoom_12 = 12,
    eRuptureFarmsReturn_13 = 13,
    eForestChase_14 = 14,
    eDesertEscape_15 = 15,
};

struct Path_TLV;
class Map;

using PathData = relive::PathData;
using PathBlyRec = relive::PathBlyRec;
using FmvInfo = relive::FmvInfoEntry;
using SoundBlockInfo = relive::SoundBlockInfo;
using PathRoot = relive::PathRoot;




s32 Path_Format_CameraName(char_type* pNameBuffer, EReliveLevelIds level, s16 path, s16 camera);

const char_type* CdLvlName(EReliveLevelIds lvlId);

const char_type* Path_Get_Lvl_Name(EReliveLevelIds lvlId);













} // namespace AO
