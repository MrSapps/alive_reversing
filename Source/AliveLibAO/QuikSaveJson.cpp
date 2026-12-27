#include "stdafx_ao.h"
#include "QuikSaveJson.hpp"
#include "../relive_lib/data_conversion/SaveFile.hpp"
#include "QuikSave.hpp"
#include <nlohmann/json.hpp>
#include <string>
#include <type_traits>
#include <vector>

namespace AO {

static std::string BytesToHex(const u8* pData, std::size_t size)
{
    static const char kDigits[] = "0123456789abcdef";
    std::string out;
    out.resize(size * 2);
    for (std::size_t i = 0; i < size; i++)
    {
        out[i * 2] = kDigits[pData[i] >> 4];
        out[i * 2 + 1] = kDigits[pData[i] & 0xF];
    }
    return out;
}

static std::vector<u8> HexToBytes(const std::string& text)
{
    auto nibble = [](char c) -> u8
    {
        if (c >= '0' && c <= '9')
        {
            return static_cast<u8>(c - '0');
        }
        return static_cast<u8>((c | 0x20) - 'a' + 10);
    };
    std::vector<u8> out(text.size() / 2);
    for (std::size_t i = 0; i < out.size(); i++)
    {
        out[i] = static_cast<u8>((nibble(text[i * 2]) << 4) | nibble(text[i * 2 + 1]));
    }
    return out;
}

static nlohmann::json DataToJson(const SerializedObjectData& data)
{
    return BytesToHex(data.Data(), data.Size());
}

static void DataFromJson(const nlohmann::json& j, SerializedObjectData& data)
{
    const std::vector<u8> bytes = HexToBytes(j.get<std::string>());
    data.WriteRewind();
    data.WriteBytes(bytes.data(), bytes.size());
}

static nlohmann::json WorldInfoToJson(const QuicksaveWorldInfoBase& p)
{
    return nlohmann::json{
        {"gn_frame", p.mGnFrame},
        {"level", static_cast<s32>(p.mLevel)},
        {"path", p.mPath},
        {"cam", p.mCam},
        {"save_file_id", p.mSaveFileId},
        {"controlled_x", p.mControlledCharX},
        {"controlled_y", p.mControlledCharY},
        {"controlled_scale", p.mControlledCharAtFullScale},
        {"saved_muds", p.mRescuedMudokons},
        {"killed_muds", p.mKilledMudokons},
        {"gas_timer", p.mGasTimer},
        {"random_seed", p.mRandomSeed},
        {"leaf_rand_idx", p.mLeafRandIdx},
        {"guid_counter", p.mGuidCounter},
        {"abe_invincible", p.mAbeInvincible},
    };
}

static void WorldInfoFromJson(const nlohmann::json& j, QuicksaveWorldInfoBase& p)
{
    p.mGnFrame = j.at("gn_frame").get<s32>();
    p.mLevel = static_cast<EReliveLevelIds>(j.at("level").get<s32>());
    j.at("path").get_to(p.mPath);
    j.at("cam").get_to(p.mCam);
    j.at("save_file_id").get_to(p.mSaveFileId);
    j.at("controlled_x").get_to(p.mControlledCharX);
    j.at("controlled_y").get_to(p.mControlledCharY);
    j.at("controlled_scale").get_to(p.mControlledCharAtFullScale);
    j.at("saved_muds").get_to(p.mRescuedMudokons);
    j.at("killed_muds").get_to(p.mKilledMudokons);
    j.at("gas_timer").get_to(p.mGasTimer);
    j.at("random_seed").get_to(p.mRandomSeed);
    j.at("leaf_rand_idx").get_to(p.mLeafRandIdx);
    j.at("guid_counter").get_to(p.mGuidCounter);
    j.at("abe_invincible").get_to(p.mAbeInvincible);
}

static nlohmann::json SwitchesToJson(const SwitchStates& p)
{
    return nlohmann::json{
        {"data", std::vector<s32>(p.mData, p.mData + sizeof(p.mData))},
        {"global", std::vector<s32>(p.mGlobal, p.mGlobal + sizeof(p.mGlobal))},
    };
}

static void SwitchesFromJson(const nlohmann::json& j, SwitchStates& p)
{
    const std::vector<s32> data = j.at("data").get<std::vector<s32>>();
    const std::vector<s32> global = j.at("global").get<std::vector<s32>>();
    for (std::size_t i = 0; i < sizeof(p.mData) && i < data.size(); i++)
    {
        p.mData[i] = static_cast<s8>(data[i]);
    }
    for (std::size_t i = 0; i < sizeof(p.mGlobal) && i < global.size(); i++)
    {
        p.mGlobal[i] = static_cast<s8>(global[i]);
    }
}

static nlohmann::json ObjectDataToJson(const PendingObjectRestoreData& p)
{
    return nlohmann::json{
        {"object_states", DataToJson(p.mObjectsStateData)},
        {"object_bly_data", DataToJson(p.mObjectBlyData)},
    };
}

static void ObjectDataFromJson(const nlohmann::json& j, PendingObjectRestoreData& p)
{
    DataFromJson(j.at("object_states"), p.mObjectsStateData);
    DataFromJson(j.at("object_bly_data"), p.mObjectBlyData);
}

void to_json(nlohmann::json& j, const Quicksave& p)
{
    static_assert(std::is_trivially_copyable_v<AbeSaveState>, "Abe's save state is kept as its bytes");
    j = nlohmann::json{
        {"world_info", WorldInfoToJson(p.mWorldInfo)},
        {"switch_states", SwitchesToJson(p.mSwitchStates)},
        {"objects", ObjectDataToJson(p)},
        {"restart_path_world_info", WorldInfoToJson(p.mRestartPathWorldInfo)},
        {"restart_path_abe_state", BytesToHex(reinterpret_cast<const u8*>(&p.mRestartPathAbeState), sizeof(p.mRestartPathAbeState))},
        {"restart_path_switch_states", SwitchesToJson(p.mRestartPathSwitchStates)},
        {"restart_path_objects", ObjectDataToJson(p.mRestartPathObjectData)},
    };
    SaveFile::AddHeader(j, SaveFile::kAoWorld);
}

void from_json(const nlohmann::json& j, Quicksave& p)
{
    WorldInfoFromJson(j.at("world_info"), p.mWorldInfo);
    SwitchesFromJson(j.at("switch_states"), p.mSwitchStates);
    ObjectDataFromJson(j.at("objects"), p);
    WorldInfoFromJson(j.at("restart_path_world_info"), p.mRestartPathWorldInfo);
    const std::vector<u8> abe = HexToBytes(j.at("restart_path_abe_state").get<std::string>());
    if (abe.size() == sizeof(p.mRestartPathAbeState))
    {
        std::memcpy(static_cast<void*>(&p.mRestartPathAbeState), abe.data(), abe.size());
    }
    SwitchesFromJson(j.at("restart_path_switch_states"), p.mRestartPathSwitchStates);
    ObjectDataFromJson(j.at("restart_path_objects"), p.mRestartPathObjectData);
    p.mRestartPointOfSave = std::make_shared<RestartPoint>(p);
}

} // namespace AO
