#pragma once

#include <string>

// What the old code chose by the level an object was in, as the theme (see Themes.hpp) of its TLV. The only place that still knows which level has which look: the
// converter writes it into the TLVs it makes, and the upgrade of an older path file (PathPlacement::UpgradeToCurrent) into the TLVs that have none. The game reads the theme
// from the TLV. Levels are named as their data folder is ("mines", "mudomo_vault", "scrabania_temple" ...).
class ThemeSelection final
{
public:
    // The TLV types that have a theme beside doors (whose theme the converter takes from the door's own look). The names are the json's
    static bool HasTheme(const std::string& tlvType)
    {
        return tlvType == "lift_point" || tlvType == "trap_door" || tlvType == "slam_door" || tlvType == "foot_switch" || tlvType == "lever" || tlvType == "pull_ring_rope" || tlvType == "falling_item";
    }

    // The theme the old code gave an object of this type (the json's name) in this level of this game
    static const char* For(bool isAo, const std::string& level, const std::string& tlvType)
    {
        if (tlvType == "lift_point")
        {
            return isAo ? AoLift(level) : (IsVault(level) || level == "necrum") ? "Necrum" : "Mines";
        }
        if (tlvType == "trap_door")
        {
            return isAo ? AoTrapDoor(level) : IsVault(level) ? "Tribal" : "Industrial";
        }
        if (tlvType == "slam_door")
        {
            return (IsVault(level) || level == "necrum") ? "Vault" : "Industrial";
        }
        if (tlvType == "foot_switch")
        {
            if (isAo)
            {
                return "Temple";
            }
            if (IsVault(level))
            {
                return "Vault";
            }
            return (level == "bonewerkz" || level == "bonewerkz_ender") ? "Bonewerkz" : "Industrial";
        }
        if (tlvType == "lever")
        {
            return isAo ? AoLever(level) : "Default";
        }
        if (tlvType == "pull_ring_rope")
        {
            return isAo ? AoPullRingRope(level) : "Industrial";
        }
        if (tlvType == "falling_item")
        {
            // AE: the crate in Bonewerkz; AO: the meat in the Rupture Farms levels that have it
            return isAo ? ((level == "rupture_farms" || level == "rupture_farms_return") ? "Meat" : "Rock") : (level == "bonewerkz" ? "Crate" : "Rock");
        }
        return "";
    }

private:
    static bool IsVault(const std::string& level)
    {
        return level == "mudomo_vault" || level == "mudanchee_vault" || level == "mudanchee_vault_ender" || level == "mudomo_vault_ender";
    }

    static bool IsFarms(const std::string& level)
    {
        return level == "rupture_farms" || level == "board_room" || level == "rupture_farms_return";
    }

    static const char* AoLift(const std::string& level)
    {
        if (IsFarms(level))
        {
            return "RuptureFarms";
        }
        if (level == "monsaic_lines")
        {
            return "Lines";
        }
        if (level == "scrabania")
        {
            return "Desert";
        }
        if (level == "scrabania_temple" || level == "scrabania_temple_escape")
        {
            return "Desert2";
        }
        return "Forest";
    }

    static const char* AoTrapDoor(const std::string& level)
    {
        if (IsFarms(level))
        {
            return "RuptureFarms";
        }
        if (level == "scrabania" || level == "scrabania_temple" || level == "scrabania_temple_escape")
        {
            return "Desert";
        }
        return "Lines";
    }

    static const char* AoLever(const std::string& level)
    {
        if (IsFarms(level) || level == "stock_yards" || level == "stock_yards_return")
        {
            return "RuptureFarms";
        }
        return level == "monsaic_lines" ? "Lines" : "Default";
    }

    static const char* AoPullRingRope(const std::string& level)
    {
        if (IsFarms(level))
        {
            return "Farms";
        }
        if (level == "scrabania")
        {
            return "Desert";
        }
        if (level == "scrabania_temple" || level == "scrabania_temple_escape")
        {
            return "Desert2";
        }
        return "Default";
    }
};
