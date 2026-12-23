// What Abe's Oddysee plays by level: the rows of its music controller's per level tables and the music types that play something else on one level, as the
// "sound_environment" of level_info.json. CONVERSION ONLY (see AEOriginalTables.cpp).
#include "../../../AliveLibAO/stdafx_ao.h"
#include "OriginalMusic.hpp"
#include "../../Function.hpp"
#include "../../Sound/Midi.hpp"
#include "../../../AliveLibAO/PathData.hpp"
#include "nlohmann/json.hpp"

namespace AO {

struct MusicController_Record3_Sub final
{
    s32 field_0_count;
    s16 field_4_min;
    s16 field_6_max;
};
ALIVE_ASSERT_SIZEOF(MusicController_Record3_Sub, 8);

struct MusicController_Record3 final
{
    MusicController_Record3_Sub field_0[3];
    s16 field_18;
    s16 field_1A;
};
ALIVE_ASSERT_SIZEOF(MusicController_Record3, 0x1C);

const MusicController_Record3 rec3s_4CD798[16] = {
    {{{640, 112, 116}, {-1, 107, 111}, {-1, 0, 0}}, 1u, 0u},
    {{{320, 97, 100}, {640, 94, 96}, {-1, 90, 93}}, 1u, 0u},
    {{{512, 81, 85}, {1024, 76, 80}, {-1, 71, 75}}, 1u, 0u},
    {{{640, 54, 57}, {1280, 51, 53}, {-1, 48, 50}}, 4u, 0u},
    {{{512, 64, 64}, {1024, 63, 63}, {-1, 62, 62}}, 1u, 0u},
    {{{640, 40, 44}, {-1, 35, 39}, {-1, 0, 0}}, 1u, 0u},
    {{{640, 40, 44}, {-1, 35, 39}, {-1, 0, 0}}, 1u, 0u},
    {{{-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{640, 14, 18}, {1280, 9, 13}, {-1, 6, 8}}, 1u, 0u},
    {{{448, 27, 28}, {896, 25, 26}, {-1, 23, 24}}, 1u, 0u},
    {{{640, 112, 116}, {-1, 107, 111}, {-1, 0, 0}}, 1u, 0u},
    {{{-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{320, 97, 100}, {640, 94, 96}, {-1, 90, 93}}, 1u, 0u},
    {{{-1, 68, 68}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{-1, 32, 32}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u}};

struct MusicController_Record final
{
    s16 field_0_seqIdx;
    s16 field_2;
    s32 field_4;
    s16 field_8_bAmibentEnabled;
    s16 field_A;
    s16 field_C;
    s16 field_E;
};
ALIVE_ASSERT_SIZEOF(MusicController_Record, 0x10);

const MusicController_Record array_1_stru_4CD958[] = {
    {-1, 0, 1, 1, 0, 0, 0},
    {101, 0, 20, 0, 0, 0, 0},
    {87, 0, 16, 0, 0, 0, 0},
    {59, 0, 20, 0, 0, 0, 0},
    {65, 0, 16, 0, 0, 0, 0},
    {45, 0, 16, 0, 0, 0, 0},
    {45, 0, 16, 0, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {20, 0, 20, 0, 0, 0, 0},
    {29, 0, 16, 0, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {101, 0, 20, 0, 0, 0, 0},
    {65, 0, 16, 0, 0, 0, 0},
    {29, 0, 16, 0, 0, 0, 0}};

const MusicController_Record array_2_stru_4CDA58[] = {
    {-1, 0, 1, 1, 0, 0, 0},
    {102, 0, 20, 0, 0, 0, 0},
    {88, 0, 16, 0, 0, 0, 0},
    {60, 0, 20, 0, 0, 0, 0},
    {66, 0, 16, 0, 0, 0, 0},
    {46, 0, 16, 0, 0, 0, 0},
    {46, 0, 16, 0, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {21, 0, 20, 0, 0, 0, 0},
    {30, 0, 16, 0, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {102, 0, 20, 0, 0, 0, 0},
    {66, 0, 16, 0, 0, 0, 0},
    {30, 0, 16, 0, 0, 0, 0}};

const MusicController_Record array_3_stru_4CDB58[] = {
    {-1, 0, 1, 1, 0, 0, 0},
    {103, 0, 20, 0, 0, 0, 0},
    {89, 0, 16, 0, 0, 0, 0},
    {61, 0, 20, 0, 0, 0, 0},
    {67, 0, 16, 0, 0, 0, 0},
    {47, 0, 16, 0, 0, 0, 0},
    {47, 0, 16, 0, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {22, 0, 20, 0, 0, 0, 0},
    {31, 0, 16, 0, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {-1, 0, 1, 1, 0, 0, 0},
    {103, 0, 20, 0, 0, 0, 0},
    {67, 0, 16, 0, 0, 0, 0},
    {31, 0, 16, 0, 0, 0, 0},

    // TODO: Are these part of something else?
    {20, 20, 1310736, 16, 16, 16, 1},
    {20, 16, 65556, 1, 20, 16, 16}};


} // namespace AO

nlohmann::json OriginalMusic::AoEnvironment(s32 level)
{
    const AO::MusicController_Record3& amb = AO::rec3s_4CD798[level];
    nlohmann::json ambient = nlohmann::json::array();
    for (const AO::MusicController_Record3_Sub& sub : amb.field_0)
    {
        ambient.push_back({sub.field_0_count, sub.field_4_min, sub.field_6_max});
    }
    auto record = [&](const AO::MusicController_Record* pTable)
    {
        const AO::MusicController_Record& r = pTable[level];
        return nlohmann::json::array({static_cast<s32>(r.field_0_seqIdx), r.field_4, static_cast<s32>(r.field_8_bAmibentEnabled)});
    };
    nlohmann::json records = nlohmann::json::object();
    records["chase"] = record(AO::array_1_stru_4CD958);
    records["slog_chase"] = record(AO::array_2_stru_4CDA58);
    records["possessed"] = record(AO::array_3_stru_4CDB58);

    // The music types the code played something else for on these levels (sequence, beats to wait)
    nlohmann::json overrides = nlohmann::json::object();
    switch (static_cast<AO::LevelIds>(level))
    {
        case AO::LevelIds::eLines_2:
            overrides["abe_on_elum"] = {86, 16};
            break;
        case AO::LevelIds::eForest_3:
            overrides["abe_on_elum"] = {58, 20};
            break;
        case AO::LevelIds::eDesert_8:
            overrides["abe_on_elum"] = {19, 20};
            break;
        case AO::LevelIds::eBoardRoom_12:
            overrides["intense_chase"] = {102, 1};
            break;
        case AO::LevelIds::eForestChase_14:
            overrides["type11"] = {69, 16};
            overrides["type12"] = {70, 16};
            break;
        case AO::LevelIds::eDesertEscape_15:
            overrides["type11"] = {33, 16};
            overrides["type12"] = {34, 32};
            break;
        default:
            break;
    }
    // Rupture Farms, the Board Room and Rupture Farms return have the metal sounds; the doors' alarm is in the first and the last; the other laugh in the last two
    const bool industrial = level == 1 || level == 12 || level == 13;
    return {{"ambient", ambient}, {"ambient_repeat", amb.field_18}, {"records", records}, {"overrides", overrides}, {"industrial_machines", industrial}, {"industrial_steps", industrial}, {"door_alarm", level == 1 || level == 13}, {"laugh_variant", level == 12 || level == 13}};
}
