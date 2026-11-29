#pragma once

// What Abe's Exoddus hard-coded per level and per path (AEOriginalTables.cpp). CONVERSION ONLY: only the converter and the upgrade of older converted data read these (see
// Source/Tools/editor/DATA_DRIVEN.md section 6). Game code does not include this.

#include "../../../AliveLibAE/PathData.hpp"

struct PathRootContainer final
{
    relive::PathRoot paths[17];
};

// All real, unique FMV (.DDV) filenames referenced by any level's FmvInfo table: used to drive FMV data conversion
[[nodiscard]] const relive::PathBlyRec* Path_Get_Bly_Record(EReliveLevelIds lvlId, u16 pathId);
relive::FmvInfoEntry* Path_Get_FMV_Record(EReliveLevelIds lvlId, u16 fmvId);
[[nodiscard]] std::vector<std::string> Path_GetAllFmvNames();
s16 Path_Get_Num_Paths(EReliveLevelIds lvlId);
s16 Path_Get_Unknown(EReliveLevelIds lvlId);
const char_type* Path_Get_BndName(EReliveLevelIds lvlId);
relive::SoundBlockInfo* Path_Get_MusicInfo(EReliveLevelIds lvlId);
const char_type* Path_Get_BsqFileName(EReliveLevelIds lvlId);
s32 Path_Get_Paths_Count();
relive::PathRoot* Path_Get_PathRoot(s32 lvlId);
CollisionInfo* GetCollisions(s32 lvlId);
relive::PathData* GetPathData(s32 lvlId);
