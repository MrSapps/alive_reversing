#include "LevelColours.hpp"
#include "nlohmann/json.hpp"

void LevelColours::Read(const nlohmann::json& json, LevelInfo& info)
{
    if (json.contains("tints") && json["tints"].is_object())
    {
        // What the level says replaces what was there (a path of an ender level has its own)
        info.mTints.clear();
        for (auto it = json["tints"].begin(); it != json["tints"].end(); ++it)
        {
            if (it.value().is_array() && it.value().size() == 3)
            {
                info.mTints[it.key()] = {static_cast<u8>(it.value()[0].get<s32>()), static_cast<u8>(it.value()[1].get<s32>()), static_cast<u8>(it.value()[2].get<s32>())};
            }
        }
    }
    if (json.contains("palettes") && json["palettes"].is_object())
    {
        info.mPalettes.clear();
        for (auto it = json["palettes"].begin(); it != json["palettes"].end(); ++it)
        {
            if (it.value().is_string())
            {
                info.mPalettes[it.key()] = it.value().get<std::string>();
            }
        }
    }
}

bool LevelColours::Tint(const LevelInfo& info, const std::string& tintClass, u8& r, u8& g, u8& b)
{
    const auto it = info.mTints.find(tintClass);
    if (it == info.mTints.end())
    {
        return false;
    }
    r = it->second[0];
    g = it->second[1];
    b = it->second[2];
    return true;
}

const std::string& LevelColours::Palette(const LevelInfo& info, const std::string& tintClass)
{
    static const std::string kNone;
    const auto it = info.mPalettes.find(tintClass);
    return it == info.mPalettes.end() ? kNone : it->second;
}
