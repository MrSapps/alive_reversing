#include "stdafx.h"
#include "PathData.hpp"
#include "../relive_lib/LevelRegistry.hpp"
#include "../relive_lib/MapWrapper.hpp"
#include <stdio.h>

// The original game's short names of its levels (the "MI" of "MIP01C03.CAM") and the names of their files: the save names, the pause menu and the demo files still go by them.
struct LevelCodes final
{
    const char_type* mCode;
    const char_type* mCdName;
};

static const LevelCodes kLevelCodes[17] = {
    {"ST", "\\ST.LVL;1"},
    {"MI", "\\MI.LVL;1"},
    {"NE", "\\NE.LVL;1"},
    {"PV", "\\PV.LVL;1"},
    {"SV", "\\SV.LVL;1"},
    {"FD", "\\FD.LVL;1"},
    {"BA", "\\BA.LVL;1"},
    {"SV", "\\SV.LVL;1"},
    {"BW", "\\BW.LVL;1"},
    {"BR", "\\BR.LVL;1"},
    {"BM", "\\BM.LVL;1"},
    {"PV", "\\PV.LVL;1"},
    {"FD", "\\FD.LVL;1"},
    {"BA", "\\BA.LVL;1"},
    {"BW", "\\BW.LVL;1"},
    {"TL", "\\TL.LVL;1"},
    {"CR", "\\CR.LVL;1"},
};

// The SEQ table: which SEQ file a sequence id plays, and how loud (the SEQ ids are the engine's, not a level's)
SeqHandleTable sSeqData = {
    {{"OPTAMB.SEQ", 0, 0u, 60u, -1, {}},
     {"MINESAMB.SEQ", 0, 0u, 60u, -1, {}},
     {"PARAMB.SEQ", 0, 0u, 60u, -1, {}},
     {"SCRAMB.SEQ", 0, 0u, 60u, -1, {}},
     {"FEECOAMB.SEQ", 0, 0u, 90u, -1, {}},
     {"BREWAMB.SEQ", 0, 0u, 40u, -1, {}},
     {"BONEAMB.SEQ", 0, 0u, 90u, -1, {}},
     {"BARRAMB.SEQ", 0, 0u, 60u, -1, {}},
     {"NECRAMB.SEQ", 0, 0u, 80u, -1, {}},
     {"GUN.SEQ", 0, 0u, 40u, -1, {}},
     {"OHM.SEQ", 0, 0u, 80u, -1, {}},
     {"MUDOHM.SEQ", 0, 0u, 80u, -1, {}},
     {"SSCRATCH.SEQ", 0, 0u, 55u, -1, {}},
     {"PANTING.SEQ", 0, 0u, 45u, -1, {}},
     {"SLIGBOMB.SEQ", 0, 0u, 127u, -1, {}},
     {"SLIGBOM2.SEQ", 0, 0u, 127u, -1, {}},
     {"OOPS.SEQ", 0, 0u, 40u, -1, {}},
     {"PIGEONS.SEQ", 0, 0u, 40u, -1, {}},
     {"STOPIT.SEQ", 0, 0u, 100u, -1, {}},
     {"WHEEL.SEQ", 0, 0u, 127u, -1, {}},
     {"PARALLYA.SEQ", 0, 0u, 127u, -1, {}},
     {"PATROL.SEQ", 0, 0u, 60u, -1, {}},
     {"SLEEPING.SEQ", 0, 0u, 60u, -1, {}},
     {"ONCHAIN.SEQ", 0, 0u, 60u, -1, {}},
     {"SLOSLEEP.SEQ", 0, 0u, 60u, -1, {}},
     {"PARAPANT.SEQ", 0, 0u, 35u, -1, {}},
     {"FLEECHES.SEQ", 0, 0u, 60u, -1, {}},
     {"MYSTERY1.SEQ", 0, 0u, 60u, -1, {}},
     {"MYSTERY2.SEQ", 0, 0u, 60u, -1, {}},
     {"NEGATIV1.SEQ", 0, 0u, 60u, -1, {}},
     {"NEGATIV3.SEQ", 0, 0u, 60u, -1, {}},
     {"POSITIV1.SEQ", 0, 0u, 60u, -1, {}},
     {"POSITIV9.SEQ", 0, 0u, 60u, -1, {}},
     {"NE_1_1.SEQ", 0, 0u, 100u, -1, {}},
     {"NE_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"NE_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"NE_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"NE_5_1.SEQ", 0, 0u, 100u, -1, {}},
     {"NE_6_1.SEQ", 0, 0u, 100u, -1, {}},
     {"NE_7_1.SEQ", 0, 0u, 100u, -1, {}},
     {"NE_8_1.SEQ", 0, 0u, 100u, -1, {}},
     {"NE_9_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_1_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_5_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_6_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_7_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_8_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PV_9_1.SEQ", 0, 0u, 100u, -1, {}},
     {"PVEND_3.SEQ", 0, 0u, 100u, -1, {}},
     {"PVEND_4.SEQ", 0, 0u, 100u, -1, {}},
     {"PVEND_5.SEQ", 0, 0u, 100u, -1, {}},
     {"PVEND_6.SEQ", 0, 0u, 100u, -1, {}},
     {"PVEND_7.SEQ", 0, 0u, 100u, -1, {}},
     {"PVEND_8.SEQ", 0, 0u, 100u, -1, {}},
     {"PVEND_9.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_1_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_5_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_6_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_7_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_8_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SV_9_1.SEQ", 0, 0u, 100u, -1, {}},
     {"SVEND_3.SEQ", 0, 0u, 100u, -1, {}},
     {"SVEND_4.SEQ", 0, 0u, 100u, -1, {}},
     {"SVEND_5.SEQ", 0, 0u, 100u, -1, {}},
     {"SVEND_6.SEQ", 0, 0u, 100u, -1, {}},
     {"SVEND_7.SEQ", 0, 0u, 100u, -1, {}},
     {"SVEND_8.SEQ", 0, 0u, 100u, -1, {}},
     {"SVEND_9.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_1_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_5_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_6_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_8_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_9_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FE_10_1.SEQ", 0, 0u, 100u, -1, {}},
     {"FEEND_3.SEQ", 0, 0u, 100u, -1, {}},
     {"FEEND_4.SEQ", 0, 0u, 100u, -1, {}},
     {"FEEND_5.SEQ", 0, 0u, 100u, -1, {}},
     {"FEEND_6.SEQ", 0, 0u, 100u, -1, {}},
     {"BA_1_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BA_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BA_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BA_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BA_5_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BA_6_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BAEND_3.SEQ", 0, 0u, 100u, -1, {}},
     {"BAEND_4.SEQ", 0, 0u, 100u, -1, {}},
     {"BAEND_5.SEQ", 0, 0u, 100u, -1, {}},
     {"BAEND_6.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_1_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_5_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_6_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_8_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_9_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BW_10_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BWEND_3.SEQ", 0, 0u, 127u, -1, {}},
     {"BWEND_4.SEQ", 0, 0u, 100u, -1, {}},
     {"BWEND_5.SEQ", 0, 0u, 100u, -1, {}},
     {"BWEND_6.SEQ", 0, 0u, 100u, -1, {}},
     {"BWEND_8.SEQ", 0, 0u, 100u, -1, {}},
     {"BWEND_9.SEQ", 0, 0u, 100u, -1, {}},
     {"BWEND_10.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_1_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_5_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_6_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_8_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_9_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BR_10_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BREND_1.SEQ", 0, 0u, 100u, -1, {}},
     {"BREND_2.SEQ", 0, 0u, 100u, -1, {}},
     {"BREND_3.SEQ", 0, 0u, 100u, -1, {}},
     {"BREND_4.SEQ", 0, 0u, 100u, -1, {}},
     {"BREND_5.SEQ", 0, 0u, 100u, -1, {}},
     {"BREND_6.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_1_1.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_5_1.SEQ", 0, 0u, 115u, -1, {}},
     {"MI_6_1.SEQ", 0, 0u, 100u, -1, {}},
     {"OP_2_1.SEQ", 0, 0u, 100u, -1, {}},
     {"OP_2_2.SEQ", 0, 0u, 100u, -1, {}},
     {"OP_2_3.SEQ", 0, 0u, 100u, -1, {}},
     {"OP_3_1.SEQ", 0, 0u, 100u, -1, {}},
     {"OP_3_2.SEQ", 0, 0u, 100u, -1, {}},
     {"OP_4_1.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_8_1.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_9_1.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_10_1.SEQ", 0, 0u, 100u, -1, {}},
     {"MI_10_1.SEQ", 0, 0u, 100u, -1, {}},
     {nullptr, 0, 0u, 0u, 0, {}}}};

SeqHandleTable gSeqData = sSeqData;

void Path_Format_CameraName(char_type* pStrBuffer, EReliveLevelIds levelId, s16 pathId, s16 cameraId)
{
    if (LevelRegistry::IsModLevel(levelId))
    {
        // A mod level has no code of the original game: its name's first two letters
        const std::string name = LevelRegistry::Name(levelId);
        sprintf(pStrBuffer, "%c%cP%02dC%02d.CAM", static_cast<char_type>(toupper(name[0])), static_cast<char_type>(toupper(name.size() > 1 ? name[1] : '_')), pathId, cameraId);
        return;
    }
    sprintf(pStrBuffer, "%sP%02dC%02d.CAM", Path_Get_Lvl_Name(levelId), pathId, cameraId);
}

const char_type* CdLvlName(EReliveLevelIds lvlId)
{
    return kLevelCodes[static_cast<s32>(MapWrapper::ToAE(lvlId))].mCdName;
}

const char_type* Path_Get_Lvl_Name(EReliveLevelIds lvlId)
{
    return kLevelCodes[static_cast<s32>(MapWrapper::ToAE(lvlId))].mCode;
}
