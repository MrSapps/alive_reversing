// What Abe's Exoddus plays by level: the rows of its music controller's per level tables, as the "sound_environment" of level_info.json.
// CONVERSION ONLY (see AEOriginalTables.cpp).
#include "../../../AliveLibAE/stdafx.h"
#include "OriginalMusic.hpp"
#include "../../Function.hpp"
#include "../../Sound/Midi.hpp"
#include "nlohmann/json.hpp"

struct MusicController_Record3_Sub final
{
    s16 field_0;
    s8 field_2_min;
    s8 field_3_max;
};
ALIVE_ASSERT_SIZEOF(MusicController_Record3_Sub, 4);

struct MusicController_Record3 final
{
    MusicController_Record3_Sub field_0[3];
    u8 field_C_repeat_count;
    u8 field_D_padding;
};
ALIVE_ASSERT_SIZEOF(MusicController_Record3, 0xE);

// TODO: 17 = max levels?

const MusicController_Record3 stru_55D1E0[17] = {
    {{{2048, 107, 108}, {-1, 109, 109}, {-1, 0, 0}}, 1u, 0u},
    {{{320, 103, 103}, {1280, 102, 102}, {-1, 101, 101}}, 1u, 0u},
    {{{512, 8, 8}, {512, 7, 7}, {-1, 6, 6}}, 1u, 0u},
    {{{512, 17, 17}, {512, 16, 16}, {-1, 15, 15}}, 1u, 0u},
    {{{1024, 33, 33}, {512, 32, 32}, {-1, 31, 31}}, 1u, 0u},
    {{{640, 49, 49}, {640, 48, 48}, {-1, 47, 47}}, 1u, 0u},
    {{{640, 62, 62}, {640, 61, 61}, {-1, 60, 60}}, 1u, 0u},
    {{{-1, 40, 40}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{320, 72, 72}, {320, 71, 71}, {-1, 70, 70}}, 1u, 0u},
    {{{320, 88, 88}, {320, 87, 87}, {-1, 86, 86}}, 1u, 0u},
    {{{512, 97, 97}, {-1, 96, 97}, {-1, -1, -1}}, 1u, 0u},
    {{{-1, 24, 24}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{-1, 56, 56}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{-1, 66, 66}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{-1, 79, 79}, {-1, -1, -1}, {-1, -1, -1}}, 1u, 0u},
    {{{320, 103, 103}, {1280, 102, 102}, {-1, 101, 101}}, 1u, 0u},
    {{{-1, 111, 111}, {-1, 0, 0}, {-1, 0, 0}}, 1u, 0u}};

enum class AmbientMusic : s8
{
    eOff = 0,
    eOn = 1
};

struct MusicController_Record final
{
    s8 field_0_seq_id_idx;
    s8 field_1_unused;
    AmbientMusic field_2_bAmbient_music_enabled;
    s8 field_3_padding;
};
ALIVE_ASSERT_SIZEOF(MusicController_Record, 0x4);

const MusicController_Record tension_55D2D0[17] = {
    {SeqId::BonewerkzEnderChase2_111, 16u, AmbientMusic::eOff, 0u},
    {SeqId::BonewerkzChase2_104, 20u, AmbientMusic::eOff, 0u},
    {SeqId::HitBottomOfDeathPit_9, 20u, AmbientMusic::eOff, 0u},
    {SeqId::AbeStopIt_18, 16u, AmbientMusic::eOff, 0u},
    {SeqId::NecrumCalm2_34, 16u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoSafeTension_50, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheePossess_63, 20u, AmbientMusic::eOff, 0u},
    {SeqId::NecrumSafeTension_41, 28u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheeEnderSafeTension_73, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BarracksCalm1_89, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BonewerkzCalm2_98, 20u, AmbientMusic::eOff, 0u},
    {SeqId::ParamiteNearby_25, 28u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoEnderSafeTension_57, 28u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheeEnderCalm_67, 28u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoTension2_80, 28u, AmbientMusic::eOff, 0u},
    {SeqId::BonewerkzChase2_104, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOn, 0u}};

const MusicController_Record chase_55D314[17] = {
    {SeqId::BonewerkzEnderSafeTension_112, 16u, AmbientMusic::eOff, 0u},
    {SeqId::BonewerkzSafeTension_105, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudokonChant1_10, 20u, AmbientMusic::eOff, 0u},
    {SeqId::WheelSqueak_19, 16u, AmbientMusic::eOff, 0u},
    {SeqId::NecrumCalm1_35, 16u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoEnderCalm_51, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheeTension2_64, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoCalm3_42, 28u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoCalm3_74, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BarracksTension_90, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BonewerkzCalm1_99, 20u, AmbientMusic::eOff, 0u},
    {SeqId::SleepingFleechOffscreen_26, 28u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheeCalm3_58, 28u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheeEnderTension1_68, 28u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoChase2_81, 28u, AmbientMusic::eOff, 0u},
    {SeqId::BonewerkzSafeTension_105, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOn, 0u}};

const MusicController_Record possessed_55D358[17] = {
    {-1, 1u, AmbientMusic::eOn, 0u},
    {SeqId::BonewerkzEnderCalm_106, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudokonChant_11, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MainMenuParamiteAttack_20, 16u, AmbientMusic::eOff, 0u},
    {SeqId::NecrumTension1_36, 16u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoEnderTension1_52, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheeChase2_65, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoCalm2_43, 28u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoCalm2_75, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BarracksPossess_91, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BonewerkzTension1_100, 20u, AmbientMusic::eOff, 0u},
    {SeqId::ToCalm1_27, 28u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheeCalm2_59, 28u, AmbientMusic::eOff, 0u},
    {SeqId::MudancheePossess_69, 28u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoSafeTension_82, 28u, AmbientMusic::eOff, 0u},
    {SeqId::BonewerkzEnderCalm_106, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOn, 0u}};

const MusicController_Record slogTension_55D39C[17] = {
    {-1, 1u, AmbientMusic::eOn, 0u},
    {SeqId::BreweryCalm3_113, 20u, AmbientMusic::eOff, 0u},
    {SeqId::Scratching_12, 20u, AmbientMusic::eOff, 0u},
    {SeqId::WalkingSligOffscreen_21, 20u, AmbientMusic::eOff, 0u},
    {SeqId::NecrumPossess_37, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoEnderPossess_53, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoCalm1_44, 20u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoCalm1_76, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BarracksChase_92, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::ToCalm2_28, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoEnderCalm_83, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BreweryCalm3_113, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOn, 0u}};

const MusicController_Record slogChase_55D3E0[17] = {
    {-1, 1u, AmbientMusic::eOn, 0u},
    {SeqId::BreweryCalm2_114, 20u, AmbientMusic::eOff, 0u},
    {SeqId::Empty_13, 20u, AmbientMusic::eOff, 0u},
    {SeqId::SleepingSligOffscreen_22, 20u, AmbientMusic::eOff, 0u},
    {SeqId::NecrumChase1_38, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoEnderChase1_54, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoTension1_45, 20u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoTension1_77, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BarracksEnderCalm_93, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::DeathDrums_29, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoEnderTension_84, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BreweryCalm2_114, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOn, 0u}};

const MusicController_Record slogChaseTension_55D424[17] = {
    {-1, 1u, AmbientMusic::eOn, 0u},
    {SeqId::BreweryCalm1_115, 20u, AmbientMusic::eOff, 0u},
    {SeqId::Explosion1_14, 20u, AmbientMusic::eOff, 0u},
    {SeqId::AwakeSlogOffscreen_23, 20u, AmbientMusic::eOff, 0u},
    {SeqId::NecrumTension2_39, 20u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoEnderTension2_55, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::MudomoChase1_46, 20u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoPossess_78, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BarracksEnderTension_94, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::AbeDeathDrums_30, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOff, 0u},
    {SeqId::FeecoEnderPossess_85, 20u, AmbientMusic::eOff, 0u},
    {SeqId::BreweryCalm1_115, 20u, AmbientMusic::eOff, 0u},
    {-1, 1u, AmbientMusic::eOn, 0u}};


// The beat period when no music type picks one, per level (from the PS1 executable)
static const s8 kPs1DefaultBeat[17] = {16, 20, 16, 16, 16, 20, 20, 28, 20, 20, 16, 28, 28, 28, 28, 20, 16};



nlohmann::json OriginalMusic::AeEnvironment(s32 level)
{
    const MusicController_Record3& amb = stru_55D1E0[level];
    nlohmann::json ambient = nlohmann::json::array();
    for (const MusicController_Record3_Sub& sub : amb.field_0)
    {
        ambient.push_back({sub.field_0, sub.field_2_min, sub.field_3_max});
    }
    auto record = [&](const MusicController_Record* pTable)
    {
        const MusicController_Record& r = pTable[level];
        return nlohmann::json::array({static_cast<s32>(r.field_0_seq_id_idx), static_cast<s32>(r.field_1_unused), r.field_2_bAmbient_music_enabled == AmbientMusic::eOn ? 1 : 0});
    };
    nlohmann::json records = nlohmann::json::object();
    records["tension"] = record(tension_55D2D0);
    records["chase"] = record(chase_55D314);
    records["possessed"] = record(possessed_55D358);
    records["slog_tension"] = record(slogTension_55D39C);
    records["slog_chase"] = record(slogChase_55D3E0);
    records["slog_chase_tension"] = record(slogChaseTension_55D424);
    // The sounds the objects chose by the level they are in: the steps and hits of the first five, the machines of those and the four ender levels
    const bool steps = level == 1 || level == 5 || level == 6 || level == 8 || level == 9;
    const bool machines = steps || level == 10 || level == 12 || level == 13 || level == 14;
    return {{"ambient", ambient}, {"ambient_repeat", amb.field_C_repeat_count}, {"beat", kPs1DefaultBeat[level]}, {"records", records}, {"industrial_machines", machines}, {"industrial_steps", steps}};
}
