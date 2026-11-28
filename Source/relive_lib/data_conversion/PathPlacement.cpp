#include "PathPlacement.hpp"
#include "relive_tlvs_serialization.hpp"
#include <nlohmann/json.hpp>

namespace PathPlacement
{
    // Which json field says the object is half scale, per type. Slig: relive::Path_Slig::mScale, in its "slig" block.
    struct TypeEntry final
    {
        const char* mName;
        Placement::FloorRule (*mRule)();
        bool (*mHalfScale)(const nlohmann::json& object);
    };

    static bool SligHalfScale(const nlohmann::json& object)
    {
        return object.at("slig").at("scale").get<std::string>() == "half";
    }

    static const TypeEntry kTypes[] = {
        {"slig", &Placement::SligRule, &SligHalfScale},
    };

    bool HasRule(const std::string& tlvTypeName)
    {
        for (const TypeEntry& entry : kTypes)
        {
            if (tlvTypeName == entry.mName)
            {
                return true;
            }
        }
        return false;
    }

    s32 PlaceOriginals(nlohmann::json& root, Report* pReport)
    {
        const Placement::Game game = root.at("game").get<std::string>() == "AO" ? Placement::Game::eAo : Placement::Game::eAe;
        nlohmann::json& map = root.at("map");

        std::vector<PathLine> lines;
        for (const nlohmann::json& line : map.at("collisions"))
        {
            PathLine pathLine;
            line.get_to(pathLine);
            lines.push_back(pathLine);
        }

        s32 changed = 0;
        for (nlohmann::json& camera : map.at("cameras"))
        {
            if (!camera.contains("map_objects"))
            {
                continue;
            }
            // AO's grid snap is relative to the camera's left; its cameras are 1024 wide
            const s32 cameraLeft = camera.at("x").get<s32>() * 1024;
            for (nlohmann::json& object : camera.at("map_objects"))
            {
                const std::string type = object.at("tlv_type").get<std::string>();
                for (const TypeEntry& entry : kTypes)
                {
                    if (type != entry.mName)
                    {
                        continue;
                    }
                    nlohmann::json& base = object.at("base");
                    Placement::Rect original;
                    original.mX = base.at("top_left_x").get<s32>();
                    original.mY = base.at("top_left_y").get<s32>();
                    original.mW = base.at("bottom_right_x").get<s32>() - original.mX;
                    original.mH = base.at("bottom_right_y").get<s32>() - original.mY;

                    const Placement::Result result = Placement::PlaceOriginal(game, entry.mRule(), entry.mHalfScale(object), original, cameraLeft, lines);

                    base["top_left_x"] = result.mRect.mX;
                    base["top_left_y"] = result.mRect.mY;
                    base["bottom_right_x"] = result.mRect.mX + result.mRect.mW;
                    base["bottom_right_y"] = result.mRect.mY + result.mRect.mH;
                    if (!(result.mRect == original))
                    {
                        changed++;
                    }
                    if (pReport)
                    {
                        Row row;
                        row.mTlvId = base.at("id").at("guid").get<std::string>();
                        row.mTlvType = type;
                        row.mOriginal = original;
                        row.mPlaced = result.mRect;
                        row.mHasFloor = result.mPlaced;
                        row.mReason = result.mReason;
                        pReport->mRows.push_back(row);
                    }
                }
            }
        }
        return changed;
    }

    bool UpgradeToCurrent(nlohmann::json& root, Report* pReport)
    {
        if (root.at("path_version").get<s32>() >= kPlacedVersion)
        {
            return false;
        }
        PlaceOriginals(root, pReport);
        root["path_version"] = kPlacedVersion;
        return true;
    }
}
