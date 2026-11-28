#include "PathPlacement.hpp"
#include "relive_tlvs_serialization.hpp"
#include <nlohmann/json.hpp>

namespace PathPlacement
{
    // Which json field says the object is half scale, per type. Slig: relive::Path_Slig::mScale, in its "slig" block.
    // The scale of a TLV's json object: most types have it in the object, some (slig, scrab) in an object of their own name
    static bool IsHalfScale(const nlohmann::json& object, const std::string& type)
    {
        const nlohmann::json* pOwner = &object;
        if (object.contains(type) && object.at(type).is_object())
        {
            pOwner = &object.at(type);
        }
        return pOwner->contains("scale") && pOwner->at("scale").is_string() && pOwner->at("scale").get<std::string>() == "half";
    }

    // The facts of an object a rule may depend on: its enum (string) and flag fields
    static Placement::Facts FactsOf(const nlohmann::json& object, const std::string& type)
    {
        const nlohmann::json* pOwner = &object;
        if (object.contains(type) && object.at(type).is_object())
        {
            pOwner = &object.at(type);
        }
        Placement::Facts facts;
        for (auto it = pOwner->begin(); it != pOwner->end(); ++it)
        {
            if (it.value().is_string())
            {
                facts[it.key()] = it.value().get<std::string>();
            }
            else if (it.value().is_number_integer())
            {
                facts[it.key()] = std::to_string(it.value().get<s64>());
            }
            else if (it.value().is_boolean())
            {
                facts[it.key()] = it.value().get<bool>() ? "true" : "false";
            }
        }
        return facts;
    }

    bool HasRule(Placement::Game game, const std::string& tlvTypeName)
    {
        Placement::FloorRule rule;
        return Placement::RuleFor(game, tlvTypeName, Placement::Facts(), rule);
    }

    // The trap doors and lifts of a path as floor lines at the top of their rectangles (see Placement::PlatformsOf)
    static std::vector<Placement::Platform> PlatformsOf(Placement::Game game, const nlohmann::json& map)
    {
        std::vector<Placement::PlatformTlv> tlvs;
        for (const nlohmann::json& camera : map.at("cameras"))
        {
            if (!camera.contains("map_objects"))
            {
                continue;
            }
            for (const nlohmann::json& object : camera.at("map_objects"))
            {
                const std::string type = object.at("tlv_type").get<std::string>();
                if (type != "trap_door" && type != "lift_point")
                {
                    continue;
                }
                const nlohmann::json& base = object.at("base");
                Placement::PlatformTlv tlv;
                tlv.mKey = base.at("id").at("guid").get<std::string>();
                tlv.mRect.mX = base.at("top_left_x").get<s32>();
                tlv.mRect.mY = base.at("top_left_y").get<s32>();
                tlv.mRect.mW = base.at("bottom_right_x").get<s32>() - tlv.mRect.mX;
                tlv.mRect.mH = base.at("bottom_right_y").get<s32>() - tlv.mRect.mY;
                tlv.mHalfScale = object.contains("scale") && object.at("scale").is_string() && object.at("scale").get<std::string>() == "half";
                tlv.mIsLift = type == "lift_point";
                tlv.mLiftId = object.value("lift_point_id", 0);
                tlv.mIsStartPoint = object.value("is_start_point", false);
                tlv.mCameraX = camera.at("x").get<s32>();
                tlv.mCameraY = camera.at("y").get<s32>();
                tlvs.push_back(tlv);
            }
        }
        return Placement::PlatformsOf(game, tlvs);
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

        const std::vector<Placement::Platform> platforms = PlatformsOf(game, map);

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
                Placement::FloorRule rule;
                if (Placement::RuleFor(game, type, FactsOf(object, type), rule))
                {
                    nlohmann::json& base = object.at("base");
                    Placement::Rect original;
                    original.mX = base.at("top_left_x").get<s32>();
                    original.mY = base.at("top_left_y").get<s32>();
                    original.mW = base.at("bottom_right_x").get<s32>() - original.mX;
                    original.mH = base.at("bottom_right_y").get<s32>() - original.mY;

                    const Placement::Result result = Placement::PlaceOriginal(game, rule, IsHalfScale(object, type), original, cameraLeft, lines, platforms, object.at("base").at("id").at("guid").get<std::string>(), true);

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
