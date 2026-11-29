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

const std::vector<std::string>& LevelColours::KnownClasses()
{
    // The classes of the converter's table (OriginalTints) and of the engine's own asks (dove, rock, rock_sack, particle_burst, slog_gib)
    static const std::vector<std::string> classes = {"abe", "abe_gib", "bone_bag", "crawling_slig", "dove", "drill", "fleech", "foot_switch", "glukkon", "lever", "lift_point", "meat_sack", "moving_bomb", "mud_gib", "mudokon", "paramite",
                                                     "particle_burst", "pull_ring_rope", "rock", "rock_sack", "scrab", "security_claw", "security_claw_arm", "security_orb", "slam_door", "slig", "slog", "slog_gib", "slurg", "timed_mine", "trap_door", "uxb"};
    return classes;
}

const char* LevelColours::ClassOf(ReliveTypes type)
{
    switch (type)
    {
        case ReliveTypes::eSlig: return "slig";
        case ReliveTypes::eMudokon: return "mudokon";
        case ReliveTypes::eFleech: return "fleech";
        case ReliveTypes::eLiftPoint: return "lift_point";
        case ReliveTypes::eGlukkon: return "glukkon";
        case ReliveTypes::eParamite: return "paramite";
        case ReliveTypes::eScrab: return "scrab";
        case ReliveTypes::eSlog: return "slog";
        case ReliveTypes::eSlurg: return "slurg";
        case ReliveTypes::eDrill: return "drill";
        case ReliveTypes::eFootSwitch: return "foot_switch";
        case ReliveTypes::eLever: return "lever";
        case ReliveTypes::ePullRingRope: return "pull_ring_rope";
        case ReliveTypes::eTrapDoor: return "trap_door";
        case ReliveTypes::eUXB: return "uxb";
        case ReliveTypes::eMovingBomb: return "moving_bomb";
        case ReliveTypes::eCrawlingSlig: return "crawling_slig";
        case ReliveTypes::eMeatSack: return "meat_sack";
        case ReliveTypes::eBoneBag: return "bone_bag";
        case ReliveTypes::eSlamDoor: return "slam_door";
        case ReliveTypes::eSecurityOrb: return "security_orb";
        case ReliveTypes::eTimedMine: return "timed_mine";
        case ReliveTypes::eSecurityClaw: return "security_claw";
        case ReliveTypes::eRockSack: return "rock_sack";
        case ReliveTypes::eDove: return "dove";
        default: return "";
    }
}
