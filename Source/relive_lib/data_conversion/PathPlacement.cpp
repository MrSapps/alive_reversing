#include "PathPlacement.hpp"
#include <cstdlib>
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

    // Objects that can be used from more than one grid position in the original data, and the one position each keeps: where the object itself is (a door: its
    // snapped x), or, for a well, the grid position nearest the middle of its rectangle. The id carries the path and the level (its first two bytes), the evidence is
    // the spawn dump and the interaction tables (build-editor/placement_baseline/rep_final/*_interaction_table.tsv).
    struct AuthoringFix final
    {
        Placement::Game mGame;
        const char* mId;
        s32 mX;
        const char* mReason;
    };

    static const AuthoringFix kAuthoringFixes[] = {
        {Placement::Game::eAo, "{03020088-00000000-00000000-00000000}", 315, "AO monsaic_lines path 3 door, rect 304,296..351,320: usable from 315 and 340; the door object is at 315"},
        {Placement::Game::eAe, "{09010BE0-00000000-00000000-00000000}", 1766, "AE mines path 9 door, rect 1750,1382..1774,1406: usable from 1753 and 1766; the door object is at 1766"},
        {Placement::Game::eAo, "{09080898-00000000-00000000-00000000}", 1568, "AO scrabania path 9 express well, rect 1557,782..1581,827: enterable at 1568 and 1581; 1568 is nearest the middle (1569)"},
        {Placement::Game::eAo, "{0909088C-00000000-00000000-00000000}", 1321, "AO scrabania_temple path 9 local well, rect 1312,1145..1336,1169: enterable at 1321 and 1334; 1321 is nearest the middle (1324)"},
    };

    static const AuthoringFix* FixFor(Placement::Game game, const std::string& id)
    {
        for (const AuthoringFix& fix : kAuthoringFixes)
        {
            if (fix.mGame == game && id == fix.mId)
            {
                return &fix;
            }
        }
        return nullptr;
    }

    std::string Report::ToTsv() const
    {
        std::string text = "id\ttype\toriginal x,y,w,h\tplaced x,y,w,h\tfloor\treason\tauthoring fix\tproblem\n";
        for (const Row& row : mRows)
        {
            auto rect = [](const Placement::Rect& r)
            { return std::to_string(r.mX) + "," + std::to_string(r.mY) + "," + std::to_string(r.mW) + "," + std::to_string(r.mH); };
            text += row.mTlvId + "\t" + row.mTlvType + "\t" + rect(row.mOriginal) + "\t" + rect(row.mPlaced) + "\t" + (row.mHasFloor ? "yes" : "no") + "\t" + row.mReason + "\t" + row.mFix + "\t" + row.mProblem + "\n";
        }
        return text;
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
            // The bottom of the camera, where a door's ray ends (AE: AliveLibAE/Map.cpp:103-109; AO: AliveLibAO/Map.cpp:284-292 and the 120 relive_lib/GameObjects/Door.cpp adds)
            const s32 cameraBottom = game == Placement::Game::eAe ? camera.at("y").get<s32>() * 260 + 240 : camera.at("y").get<s32>() * 480 + 480;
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

                    const bool half = IsHalfScale(object, type);
                    Placement::Result result = Placement::PlaceOriginal(game, rule, IsHalfScale(object, type), original, cameraLeft, lines, platforms, object.at("base").at("id").at("guid").get<std::string>(), true, cameraBottom);
                    // Nothing of an original is rewritten but the one side of the objects with an authoring fix
                    if (!FixFor(game, base.at("id").at("guid").get<std::string>()))
                    {
                        result.mRect = original;
                    }

                    Row row;
                    row.mTlvId = base.at("id").at("guid").get<std::string>();
                    row.mTlvType = type;
                    row.mOriginal = original;
                    row.mPlaced = result.mRect;
                    row.mHasFloor = result.mPlaced;
                    row.mReason = result.mReason;

                    // A door or a well is used from the grid positions inside its rectangle: more than one is only allowed with an authoring fix that says which
                    if (type == "door" || type == "well_local" || type == "well_express")
                    {
                        const bool isDoor = type == "door";
                        const s32 positions = static_cast<s32>(Placement::UsablePositions(game, isDoor, half, original, cameraLeft, lines).size());
                        const std::vector<Placement::UsablePosition> kept = Placement::UsablePositions(game, isDoor, half, result.mRect, cameraLeft, lines);
                        const AuthoringFix* pFix = FixFor(game, row.mTlvId);
                        if (pFix)
                        {
                            row.mFix = pFix->mReason;
                            if (kept.size() != 1 || kept[0].mX != pFix->mX)
                            {
                                row.mProblem = "the authoring fix says x " + std::to_string(pFix->mX) + ", the rule keeps " + (kept.size() == 1 ? std::to_string(kept[0].mX) : std::to_string(kept.size()) + " positions");
                            }
                        }
                        else if (positions > 1)
                        {
                            row.mProblem = std::to_string(positions) + " positions can use it and it is not in the authoring table";
                        }
                    }

                    // A well's leaves come out of the middle of its rectangle and the top (the game works it out from the rectangle when the fields are 0): said in the
                    // fields now, as the rectangle is going to change
                    if ((type == "well_local" || type == "well_express") && !(result.mRect == original) && object.value("emit_leaves", false))
                    {
                        const bool ae = game == Placement::Game::eAe;
                        const s32 width = original.mW;
                        if (object.value("leaf_x", 0) == 0 || (ae && object.value("leaf_x", 0) < 0))
                        {
                            // AE: AliveLibAE/Well.cpp:74, AO: AliveLibAO/Well.cpp:101-103 (PsxToPCX: x * 40 / 23)
                            object["leaf_x"] = original.mX + (ae ? (40 * width) / 23 : (40 * width + 11) / 23) / 2;
                        }
                        if (object.value("leaf_y", 0) == 0 || (ae && object.value("leaf_y", 0) < 0))
                        {
                            object["leaf_y"] = original.mY + (ae ? 5 : 0);
                        }
                    }

                    base["top_left_x"] = result.mRect.mX;
                    base["top_left_y"] = result.mRect.mY;
                    base["bottom_right_x"] = result.mRect.mX + result.mRect.mW;
                    base["bottom_right_y"] = result.mRect.mY + result.mRect.mH;
                    if (!(result.mRect == original))
                    {
                        changed++;
                    }
                    if (!row.mProblem.empty() && pReport)
                    {
                        pReport->mProblems.push_back(row.mTlvId + " " + type + ": " + row.mProblem);
                    }
                    if (pReport)
                    {
                        pReport->mRows.push_back(row);
                    }
                }
            }
        }
        return changed;
    }

    s32 NormaliseBakedWells(nlohmann::json& root)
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
            const s32 cameraLeft = camera.at("x").get<s32>() * 1024;
            for (nlohmann::json& object : camera.at("map_objects"))
            {
                const std::string type = object.at("tlv_type").get<std::string>();
                if ((type != "well_local" && type != "well_express") || object.value("anim_id", 0) != 0)
                {
                    continue;
                }
                Placement::FloorRule rule;
                if (!Placement::RuleFor(game, type, FactsOf(object, type), rule))
                {
                    continue;
                }
                nlohmann::json& base = object.at("base");
                Placement::Rect original;
                original.mX = base.at("top_left_x").get<s32>();
                original.mY = base.at("top_left_y").get<s32>();
                original.mW = base.at("bottom_right_x").get<s32>() - original.mX;
                original.mH = base.at("bottom_right_y").get<s32>() - original.mY;
                const Placement::Result result = Placement::PlaceOriginal(game, rule, IsHalfScale(object, type), original, cameraLeft, lines, {}, std::string(), true);
                if (result.mRect == original)
                {
                    continue;
                }
                if (object.value("emit_leaves", false))
                {
                    const bool ae = game == Placement::Game::eAe;
                    if (object.value("leaf_x", 0) == 0)
                    {
                        object["leaf_x"] = original.mX + (ae ? (40 * original.mW) / 23 : (40 * original.mW + 11) / 23) / 2;
                    }
                    if (object.value("leaf_y", 0) == 0)
                    {
                        object["leaf_y"] = original.mY + (ae ? 5 : 0);
                    }
                }
                base["top_left_x"] = result.mRect.mX;
                base["top_left_y"] = result.mRect.mY;
                base["bottom_right_x"] = result.mRect.mX + result.mRect.mW;
                base["bottom_right_y"] = result.mRect.mY + result.mRect.mH;
                changed++;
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
