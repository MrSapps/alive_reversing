#include "PathAreaBoards.hpp"
#include "nlohmann/json.hpp"
#include <stdexcept>

bool PathAreaBoards::ToCameras(nlohmann::json& camerasArray, u32 pathId)
{
    bool changed = false;
    for (nlohmann::json& camera : camerasArray)
    {
        nlohmann::json& objects = camera["map_objects"];
        bool sawShown = false;
        nlohmann::json kept = nlohmann::json::array();
        for (nlohmann::json& object : objects)
        {
            if (object.at("tlv_type") == "lcd_status_board" && object.contains("hide_board"))
            {
                changed = true;
                if (object.at("hide_board").get<bool>())
                {
                    if (sawShown)
                    {
                        throw std::runtime_error("path " + std::to_string(pathId) + " camera " + camera.at("name").get<std::string>() + " has a hidden status board after a shown one: the camera property cannot say that");
                    }
                    camera["zulag_number"] = object.at("zulag_number");
                    camera["muds_in_area"] = object.at("number_of_muds");
                    continue;
                }
                object.erase("hide_board");
                sawShown = true;
            }
            else if (object.at("tlv_type") == "lcd_status_board")
            {
                sawShown = true;
            }
            kept.push_back(object);
        }
        objects = std::move(kept);
    }
    return changed;
}
