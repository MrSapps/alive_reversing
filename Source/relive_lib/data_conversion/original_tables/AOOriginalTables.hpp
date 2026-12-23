#pragma once

// What Abe's Oddysee hard-coded per level and per path (AOOriginalTables.cpp). CONVERSION ONLY: see AEOriginalTables.hpp.

#include "../../../AliveLibAO/PathData.hpp"

namespace AO {

struct PathRootContainer final
{
    PathRoot paths[16];
};

// All real, unique FMV (.DDV) filenames referenced by any level's FmvInfo table: used to drive FMV data conversion
const PathBlyRec* Path_Get_Bly_Record(EReliveLevelIds level, u16 path);
FmvInfo* Path_Get_FMV_Record(EReliveLevelIds levelId, u16 fmvId);
[[nodiscard]] std::vector<std::string> Path_GetAllFmvNames();
s16 Path_Get_Num_Paths(EReliveLevelIds lvlId);
s16 Path_Get_Unknown(EReliveLevelIds lvlId);
const char_type* Path_Get_BndName(EReliveLevelIds lvlId);
SoundBlockInfo* Path_Get_MusicInfo(EReliveLevelIds lvlId);
const char_type* Path_Get_BsqFileName(EReliveLevelIds lvlId);
s32 Path_Get_Paths_Count();
PathRoot* Path_Get_PathRoot(s32 lvlId);
s32 Path_Get_OverlayIdx(EReliveLevelIds lvlId);
CollisionInfo* GetCollisions(s32 lvlId);
PathData* GetPathData(s32 lvlId);

} // namespace AO
