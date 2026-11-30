#include "stdafx.h"
#include "Themes.hpp"
#include "data_conversion/file_system.hpp"
#include "nlohmann/json.hpp"
#include <algorithm>
#include <set>

const char* Themes::TypeName(ThemedType type)
{
    switch (type)
    {
        case ThemedType::eDoor:
            return "doors";
        case ThemedType::eLiftPoint:
            return "lifts";
        case ThemedType::eTrapDoor:
            return "trap_doors";
        case ThemedType::eSlamDoor:
            return "slam_doors";
        case ThemedType::eFootSwitch:
            return "foot_switches";
        case ThemedType::eLever:
            return "lever";
        case ThemedType::ePullRingRope:
            return "pull_ring_rope";
        case ThemedType::eFallingItem:
            return "falling_items";
        case ThemedType::eSack:
            return "sacks";
        case ThemedType::eRope:
            return "ropes";
    }
    return "";
}

static std::string TypeDir(const std::string& basePath, ThemedType type)
{
    FileSystem::Path path(basePath);
    path.Append("animations").Append(Themes::TypeName(type));
    return path.GetPath();
}

std::vector<std::string> Themes::List(FileSystem& fs, const std::vector<std::string>& searchPaths, ThemedType type)
{
    std::set<std::string> names;
    for (const std::string& basePath : searchPaths)
    {
        fs.EnumerateSubDirectories(TypeDir(basePath, type).c_str(), [&names](const char_type* name, u32)
                                   { names.insert(name); });
    }
    return std::vector<std::string>(names.begin(), names.end());
}

bool Themes::Exists(FileSystem& fs, const std::vector<std::string>& searchPaths, ThemedType type, const std::string& theme)
{
    if (theme.empty())
    {
        return false;
    }
    for (const std::string& basePath : searchPaths)
    {
        FileSystem::Path path(TypeDir(basePath, type));
        path.Append(theme);
        if (fs.DirectoryExists(path.GetPath().c_str()))
        {
            return true;
        }
    }
    return false;
}

ThemeData Themes::LoadData(FileSystem& fs, const std::vector<std::string>& searchPaths, ThemedType type, const std::string& theme)
{
    ThemeData data;
    for (const std::string& basePath : searchPaths)
    {
        FileSystem::Path path(TypeDir(basePath, type));
        path.Append(theme).Append(kDataFileName);
        const std::string text = fs.LoadToString(path.GetPath().c_str());
        if (text.empty())
        {
            continue;
        }

        const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        if (j.is_object())
        {
            data.mYAdjust = j.value("yAdjust", 0);
            data.mXOffset = j.value("xOffset", 0);
            data.mRope = j.value("rope", std::string());
            if (j.contains("ropeXOffsets") && j.at("ropeXOffsets").is_array() && j.at("ropeXOffsets").size() == 2)
            {
                data.mRopeXOffsets[0] = j.at("ropeXOffsets").at(0).get<s32>();
                data.mRopeXOffsets[1] = j.at("ropeXOffsets").at(1).get<s32>();
            }
            data.mSmashDebris = j.value("smashDebris", false);
            data.mHardHit = j.value("hardHit", true);
            data.mImagesFrom = j.value("imagesFrom", std::string());
        }
        break;
    }
    return data;
}

static const char* SackLookOf(PathThrowable throwable)
{
    switch (throwable)
    {
        case PathThrowable::eRock:
            return "Rock";
        case PathThrowable::eMeat:
            return "Meat";
        case PathThrowable::eBone:
            return "Bone";
        default:
            return nullptr;
    }
}

std::string Themes::SackThemeName(const std::string& tlvTheme, PathThrowable pathThrowable, PathThrowable ownKind)
{
    if (!tlvTheme.empty())
    {
        return tlvTheme;
    }
    if (const char* look = SackLookOf(pathThrowable))
    {
        return look;
    }
    const char* own = SackLookOf(ownKind);
    return own ? own : "Rock";
}

const char* Themes::DefaultTheme(ThemedType type, bool isAo)
{
    switch (type)
    {
        case ThemedType::eDoor:
            return isAo ? "Forest" : "Mines";
        case ThemedType::eLiftPoint:
            return isAo ? "Forest" : "Mines";
        case ThemedType::eTrapDoor:
            return isAo ? "Lines" : "Industrial";
        case ThemedType::eSlamDoor:
            return "Industrial";
        case ThemedType::eFootSwitch:
            return isAo ? "Temple" : "Industrial";
        case ThemedType::eLever:
            return isAo ? "Default" : "Industrial";
        case ThemedType::ePullRingRope:
            return isAo ? "Default" : "Industrial";
        case ThemedType::eFallingItem:
            return "Rock";
        case ThemedType::eSack:
            return "Rock";
        case ThemedType::eRope:
            return isAo ? "Lines" : "Default";
    }
    return "";
}

std::string Themes::ToJson(const ThemeData& data)
{
    nlohmann::json j = nlohmann::json::object();
    if (data.mYAdjust != 0)
    {
        j["yAdjust"] = data.mYAdjust;
    }
    if (data.mXOffset != 0)
    {
        j["xOffset"] = data.mXOffset;
    }
    if (!data.mRope.empty())
    {
        j["rope"] = data.mRope;
    }
    if (data.mRopeXOffsets[0] != 0 || data.mRopeXOffsets[1] != 0)
    {
        j["ropeXOffsets"] = {data.mRopeXOffsets[0], data.mRopeXOffsets[1]};
    }
    if (data.mSmashDebris)
    {
        j["smashDebris"] = true;
    }
    if (!data.mHardHit)
    {
        j["hardHit"] = false;
    }
    if (!data.mImagesFrom.empty())
    {
        j["imagesFrom"] = data.mImagesFrom;
    }
    return j.dump(2);
}

ThemeFacts Themes::ReadFacts(FileSystem& fs, const std::vector<std::string>& searchPaths, ThemedType type, const std::string& theme)
{
    ThemeFacts facts;
    if (!Exists(fs, searchPaths, type, theme))
    {
        return facts;
    }
    const ThemeData data = LoadData(fs, searchPaths, type, theme);
    facts.mYAdjust = data.mYAdjust;
    facts.mImages = data.mImagesFrom.empty() ? theme : data.mImagesFrom;

    const char* anim = type == ThemedType::eTrapDoor ? "TrapDoor_Closed" : type == ThemedType::eLiftPoint ? "Lift_Platform" : nullptr;
    if (anim)
    {
        for (const std::string& basePath : searchPaths)
        {
            FileSystem::Path path(TypeDir(basePath, type));
            path.Append(facts.mImages).Append(std::string(anim) + ".json");
            const std::string text = fs.LoadToString(path.GetPath().c_str());
            if (text.empty())
            {
                continue;
            }
            const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
            if (j.is_object() && j.contains("frames") && j.at("frames").is_array() && !j.at("frames").empty())
            {
                const nlohmann::json& frame = j.at("frames").at(0);
                if (frame.contains("bound_min") && frame.at("bound_min").contains("y"))
                {
                    facts.mBoundMinY = -frame.at("bound_min").at("y").get<s32>();
                }
            }
            break;
        }
    }
    return facts;
}
